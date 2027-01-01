#!/usr/bin/env python3
"""Check which driver commands (ioctls) used by vendor blobs a kernel accepts.

Two steps:

  check_ioctls.py collect OBJDIR OUT.json [--jobs N]
      For every driver built in OBJDIR that handles ioctls, ask the original
      compiler for the numeric value of each ioctl macro visible to it.

  check_ioctls.py compare OLD.json NEW.json BLOB_OR_DIR...
      OLD is the kernel the blobs are known to work with. Report which OLD
      commands appear in the blobs, and whether NEW defines the same number.

Limits:
  - ioctl numbers encode the argument size, so a grown structure is caught.
    A structure changed without changing size is not.
  - Commands a blob computes instead of storing as a constant are missed.
  - Commands without an argument are small numbers that also occur by chance.
    They are marked "weak".
  - Interfaces other than ioctls (sysfs, procfs, input events) are not checked.
"""
import argparse
import json
import os
import re
import shlex
import struct
import subprocess
import tempfile
from concurrent.futures import ThreadPoolExecutor

DIRS = ("drivers/", "sound/")
IOCTL = re.compile(r"ioctl", re.I)


def saved_command(cmd_file):
    with open(cmd_file, errors="replace") as handle:
        first = handle.readline()
    match = re.match(r"cmd_\S+ := (.*)$", first)
    if not match or " -c -o " not in first:
        return None
    command = match.group(1).split(";")[0].replace("$(pound)", "#")
    try:
        words = shlex.split(command.replace("\\#", "#"))
    except ValueError:
        return None
    source = words[-1]
    if not source.endswith(".c"):
        return None
    out = []
    skip = False
    for word in words[:-1]:
        if skip:
            skip = False
        elif word == "-o":
            skip = True
        elif word != "-c" and not word.startswith("-Wp,-MD"):
            out.append(word)
    return out, source


def find_sources(objdir):
    for top in DIRS:
        for folder, _, files in os.walk(os.path.join(objdir, top)):
            for name in files:
                if not (name.startswith(".") and name.endswith(".o.cmd")):
                    continue
                found = saved_command(os.path.join(folder, name))
                if not found:
                    continue
                path = os.path.join(objdir, found[1])
                try:
                    with open(path, errors="replace") as handle:
                        if IOCTL.search(handle.read()):
                            yield found
                except OSError:
                    pass


def evaluate(objdir, flags, source):
    """Return {macro: value} for ioctl macros visible in one source file."""
    run = lambda args: subprocess.run(
        args, cwd=objdir, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        universal_newlines=True, errors="replace")
    macros = run(flags + ["-dM", "-E", source]).stdout
    bodies = dict(re.findall(r"^#define (\w+) (.+)$", macros, re.M))
    makers = set(re.findall(r"^#define (\w+)\([^)]*\) .*\b_IO", macros, re.M))
    makers |= {"_IO", "_IOR", "_IOW", "_IOWR", "_IOC"}
    wanted = re.compile(r"\b(%s)\s*\(" % "|".join(sorted(makers)))
    names = sorted(n for n, b in bodies.items() if wanted.search(b))
    result = {}
    with tempfile.TemporaryDirectory() as tmp:
        unit = os.path.join(tmp, "unit.c")
        for _ in range(6):
            if not names:
                return result
            with open(unit, "w") as handle:
                handle.write('#include "%s"\n' % os.path.abspath(
                    os.path.join(objdir, source)))
                handle.write("#line 1 \"ioctl_probe\"\n")
                for name in names:
                    handle.write("const unsigned int ioctl_value_%s "
                                 "__attribute__((used)) = %s;\n" % (name, name))
            done = run(flags + ["-w", "-S", "-o", "-", unit])
            # Errors inside a macro name our line only in a follow-up note.
            bad = {int(n) for n in re.findall(
                r"^ioctl_probe:(\d+):", done.stderr, re.M)}
            if done.returncode == 0:
                text = done.stdout
                for name, value in re.findall(
                        r"^ioctl_value_(\w+):\s*\n\s*\.word\s+(-?\d+)",
                        text, re.M):
                    result[name] = int(value) & 0xFFFFFFFF
                for name in re.findall(
                        r"^ioctl_value_(\w+):\s*\n\s*\.(?:space|zero)\s+4",
                        text, re.M):
                    result[name] = 0
                return result
            if not bad:
                return None
            names = [n for i, n in enumerate(names, 1) if i not in bad]
    return None


def collect(args):
    sources = list(find_sources(args.objdir))
    table, failed = {}, []
    with ThreadPoolExecutor(args.jobs) as pool:
        jobs = [(s, pool.submit(evaluate, args.objdir, f, s))
                for f, s in sources]
        for source, job in jobs:
            values = job.result()
            short = re.sub(r"^.*?/(?=(?:%s))" % "|".join(DIRS), "", source)
            if values is None:
                failed.append(short)
                continue
            for name, value in values.items():
                table.setdefault(name, {}).setdefault(
                    str(value), []).append(short)
    with open(args.out, "w") as handle:
        json.dump({"ioctls": table, "failed": failed}, handle, indent=1,
                  sort_keys=True)
    print("%d source files, %d ioctl names, %d files failed"
          % (len(sources), len(table), len(failed)))
    for name in failed:
        print("  failed: " + name)


def constants(path):
    """Return (strong, weak) sets of 32-bit constants found in an ARM ELF."""
    with open(path, "rb") as handle:
        data = handle.read()
    if data[:4] != b"\x7fELF" or data[4] != 1:
        return set(), set()
    usable = len(data) & ~3
    strong = set(struct.unpack("<%dI" % (usable // 4), data[:usable]))
    weak = set()
    half = struct.unpack("<%dH" % (usable // 2), data[:usable])
    low = {}
    for i in range(len(half) - 1):
        a, b = half[i], half[i + 1]
        kind = a & 0xFBF0
        if kind in (0xF240, 0xF2C0) and not b & 0x8000:
            value = ((a & 0xF) << 12 | (a >> 10 & 1) << 11
                     | (b >> 12 & 7) << 8 | b & 0xFF)
            reg = b >> 8 & 0xF
            if kind == 0xF240:
                low[reg] = (i, value)
                weak.add(value)
            elif reg in low and i - low[reg][0] < 64:
                strong.add(value << 16 | low[reg][1])
    low = {}
    for i, word in enumerate(struct.unpack("<%dI" % (usable // 4),
                                           data[:usable])):
        kind = word & 0x0FF00000
        if kind in (0x03000000, 0x03400000):
            value = (word >> 4 & 0xF000) | word & 0xFFF
            reg = word >> 12 & 0xF
            if kind == 0x03000000:
                low[reg] = (i, value)
                weak.add(value)
            elif reg in low and i - low[reg][0] < 32:
                strong.add(value << 16 | low[reg][1])
    return strong, weak


def blob_files(paths):
    for path in paths:
        if os.path.isfile(path):
            yield path
        for folder, _, files in os.walk(path):
            for name in sorted(files):
                yield os.path.join(folder, name)


def compare(args):
    old, new = ({n: {int(v): s for v, s in values.items()}
                 for n, values in json.load(open(p))["ioctls"].items()}
                for p in (args.old, args.new))
    new_values = {v for values in new.values() for v in values}
    by_value = {}
    for name, values in old.items():
        for value, sources in values.items():
            by_value.setdefault(value, {})[name] = sources
    report = {}
    for path in blob_files(args.blobs):
        strong, weak = constants(path)
        for value, names in by_value.items():
            sized = value >> 30 != 0
            if value in strong if sized else value in weak:
                if value in new_values:
                    state = "same"
                elif any(n in new for n in names):
                    state = "changed"
                else:
                    state = "missing"
                report.setdefault((state, sized, value), []).append(
                    os.path.basename(path))
    for state in ("changed", "missing", "same"):
        for sized in (True, False):
            rows = sorted(k for k in report if k[:2] == (state, sized))
            print("\n%s%s: %d" % (state, "" if sized else " (weak)", len(rows)))
            if state == "same" and not args.verbose:
                continue
            if not sized and not args.verbose:
                continue
            for key in rows:
                names = by_value[key[2]]
                for name in sorted(names):
                    now = ",".join("%#x" % v for v in sorted(new.get(name, {})))
                    print("  %#010x %-42s now %-12s %s"
                          % (key[2], name, now or "-", names[name][0]))
                print("             used by: " + ", ".join(
                    sorted(set(report[key]))[:8]))


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    sub = commands.add_parser("collect")
    sub.add_argument("objdir")
    sub.add_argument("out")
    sub.add_argument("--jobs", type=int, default=4)
    sub.set_defaults(run=collect)
    sub = commands.add_parser("compare")
    sub.add_argument("old")
    sub.add_argument("new")
    sub.add_argument("blobs", nargs="+")
    sub.add_argument("--verbose", action="store_true")
    sub.set_defaults(run=compare)
    args = parser.parse_args()
    args.run(args)


if __name__ == "__main__":
    main()
