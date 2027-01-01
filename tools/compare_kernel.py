#!/usr/bin/env python3
"""Compare two uncompressed 32-bit ARM 3.18 kernel Images using their kallsyms.

Usage: compare_kernel.py REFERENCE_IMAGE OTHER_IMAGE [--list N]

Read-only. Reports version strings, sizes, and differences in symbol names
and symbol sizes. Symbol size is the distance to the next symbol address, so
it is approximate: alignment padding is included.
"""
import argparse
import re
import struct
from collections import Counter


def align(value, n=16):
    return (value + n - 1) & ~(n - 1)


def find_kallsyms(data):
    """Return (count, offset of the count word, addresses)."""
    count_words = len(data) // 4
    words = struct.unpack("<%dI" % count_words, data[:count_words * 4])
    best_len = best_start = start = 0
    for i in range(1, count_words + 1):
        ascending = (i < count_words and words[i] >= words[i - 1]
                     and 0xC0000000 <= words[i] < 0xC4000000)
        if not ascending:
            if i - start > best_len:
                best_len, best_start = i - start, start
            start = i
    end = best_start + best_len
    for i in range(end, end + 8):
        n = words[i]
        # Padding may precede the table, so the run can be longer than n.
        if 10000 < n <= best_len:
            return n, i * 4, words[end - n:end]
    raise SystemExit("kallsyms table not found")


def symbols(data):
    """Return a list of (address, type, name)."""
    n, pos, addresses = find_kallsyms(data)
    names = align(pos + 4)
    raw, p = [], names
    for _ in range(n):
        length = data[p]
        raw.append(data[p + 1:p + 1 + length])
        p += 1 + length
    markers = align(p)
    tokens = align(markers + 4 * ((n + 255) // 256))
    table, p = [], tokens
    for _ in range(256):
        end = data.index(b"\0", p)
        table.append(data[p:end].decode("ascii"))
        p = end + 1
    out = []
    for address, entry in zip(addresses, raw):
        text = "".join(table[b] for b in entry)
        out.append((address, text[0], text[1:]))
    return out


def base_name(name):
    """Drop compiler-generated numeric suffixes such as .12345."""
    return re.sub(r"\.\d+", "", name)


def text_sizes(syms):
    sizes = {}
    for (addr, kind, name), (following, _, _) in zip(syms, syms[1:]):
        if kind in "tT" and following > addr:
            sizes.setdefault(base_name(name), []).append(following - addr)
    return sizes


def version(data):
    match = re.search(rb"Linux version [^\0\n]{10,300}", data)
    return match.group().decode("ascii", "replace") if match else "not found"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference")
    parser.add_argument("other")
    parser.add_argument("--list", type=int, default=100, metavar="N",
                        help="maximum names to print per section")
    args = parser.parse_args()

    syms, sizes = [], []
    for label, path in (("reference", args.reference), ("other", args.other)):
        with open(path, "rb") as handle:
            data = handle.read()
        syms.append(symbols(data))
        sizes.append(text_sizes(syms[-1]))
        print("%-9s %d bytes, %d symbols" % (label, len(data), len(syms[-1])))
        print("          " + version(data))

    names = [Counter(base_name(s[2]) for s in group) for group in syms]
    for title, diff in (("only in reference", names[0] - names[1]),
                        ("only in other", names[1] - names[0])):
        print("\n%s: %d" % (title, sum(diff.values())))
        for name in sorted(diff)[:args.list]:
            print("  " + name)

    common = sizes[0].keys() & sizes[1].keys()
    changed = [n for n in common if sorted(sizes[0][n]) != sorted(sizes[1][n])]
    print("\nfunctions in both: %d, same size: %d, different size: %d"
          % (len(common), len(common) - len(changed), len(changed)))
    changed.sort(key=lambda n: -abs(sum(sizes[0][n]) - sum(sizes[1][n])))
    for name in changed[:args.list]:
        print("  %-50s %s -> %s" % (name, sizes[0][name], sizes[1][name]))


if __name__ == "__main__":
    main()
