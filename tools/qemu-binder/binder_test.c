/*
 * binder_test.c - exercise the Binder kernel driver without Android.
 *
 * Runs as the init process of a small emulated ARM system (see
 * docs/kernel-3.18.35-binder.md). run.sh builds it against the kernel header:
 *
 *   arm-linux-gnueabi-gcc -static -O2 -Wall -I KERNEL/drivers/staging/android/uapi \
 *       [-DBINDER_IPC_32BIT] binder_test.c -o init
 *
 * -DBINDER_IPC_32BIT selects protocol 7; leave it out for protocol 8.
 * For each Binder device it starts a context manager and a service, then a
 * client checks calls, callbacks, file descriptors, scatter-gather buffers,
 * failures and process deaths. SPDX-License-Identifier: GPL-2.0
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#include <linux/types.h>
#define __packed __attribute__((packed))	/* the kernel header relies on it */
#include "binder.h"

#define MAPSZ (1024 * 1024)
#define SELFTEST_MAPSZ (64 * 1024)	/* its largest pattern needs < 15 pages; more only makes it slower */
#define ALIGN8(x) (((x) + 7) & ~7u)
#define U(p) ((binder_uintptr_t)(uintptr_t)(p))
#define P(u) ((void *)(uintptr_t)(u))

enum { MGR_ADD = 1, MGR_GET, ECHO, CALLBACK, SENDFD, SLOW, SG, DIE, COUNTFD, ONEWAY, GETONEWAY, CB };

struct ctx;
typedef void (*handler)(struct ctx *, struct binder_transaction_data *);
struct ctx {
	int fd, dead;
	handler on_txn;
	uint8_t rbuf[4096];
	size_t rpos, rlen;
};
struct reply { int status; size_t len; uint8_t data[8192]; uint32_t handle; };
struct sgparent { binder_uintptr_t child; uint32_t nfds; int32_t fds[2]; };

static int checks, failures, started[2];

#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; \
	printf("  FAIL %s:%d ", #c, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)
#define MUST(c) do { if (!(c)) { printf("  FATAL %s line %d: %s\n", #c, __LINE__, \
	strerror(errno)); _exit(99); } } while (0)

/* Append whatever the driver has for us to the unread part of rbuf. */
static void bread(struct ctx *c)
{
	struct binder_write_read b = { 0 };
	int r;

	memmove(c->rbuf, c->rbuf + c->rpos, c->rlen - c->rpos);
	c->rlen -= c->rpos;
	c->rpos = 0;
	b.read_size = sizeof(c->rbuf) - c->rlen;
	b.read_buffer = U(c->rbuf + c->rlen);
	MUST(b.read_size >= 256);
	do r = ioctl(c->fd, BINDER_WRITE_READ, &b); while (r < 0 && errno == EINTR);
	MUST(r == 0);
	c->rlen += b.read_consumed;
}
/*
 * After a failed transaction or reply the driver accepts no further commands
 * from this thread until the error has been read. Read it, then send the rest.
 */
static void bwrite(struct ctx *c, const void *buf, size_t n)
{
	size_t done = 0;
	int tries;

	for (tries = 0; done < n; tries++) {
		struct binder_write_read b = { .write_size = n - done,
					       .write_buffer = U((const char *)buf + done) };
		MUST(tries < 5);
		MUST(ioctl(c->fd, BINDER_WRITE_READ, &b) == 0);
		done += b.write_consumed;
		if (done < n) bread(c);
	}
}
static void cmd32(struct ctx *c, uint32_t cmd, uint32_t v)
{
	uint32_t w[2] = { cmd, v };
	bwrite(c, w, sizeof(w));
}
static void freebuf(struct ctx *c, binder_uintptr_t p)
{
	struct { uint32_t cmd; binder_uintptr_t p; } __attribute__((packed)) w = { BC_FREE_BUFFER, p };
	bwrite(c, &w, sizeof(w));
}
static struct ctx *copen(const char *dev, handler h)
{
	struct ctx *c = calloc(1, sizeof(*c));
	MUST((c->fd = open(dev, O_RDWR | O_CLOEXEC)) >= 0);
	MUST(mmap(NULL, MAPSZ, PROT_READ, MAP_PRIVATE | MAP_NORESERVE, c->fd, 0) != MAP_FAILED);
	c->on_txn = h;
	return c;
}

/* Handle one command; returns it. Transactions are dispatched to on_txn. */
static uint32_t next(struct ctx *c, struct binder_transaction_data *tr)
{
	uint32_t cmd;
	uint8_t p[sizeof(struct binder_transaction_data) + 8];

	if (c->rpos >= c->rlen) {
		bread(c);
		if (!c->rlen) return BR_NOOP;
	}
	memcpy(&cmd, c->rbuf + c->rpos, 4);
	MUST(_IOC_SIZE(cmd) <= sizeof(p));
	memcpy(p, c->rbuf + c->rpos + 4, _IOC_SIZE(cmd));
	c->rpos += 4 + _IOC_SIZE(cmd);
	switch (cmd) {
	case BR_INCREFS: case BR_ACQUIRE: {
		uint8_t w[4 + sizeof(struct binder_ptr_cookie)];
		uint32_t d = cmd == BR_INCREFS ? BC_INCREFS_DONE : BC_ACQUIRE_DONE;
		memcpy(w, &d, 4); memcpy(w + 4, p, sizeof(w) - 4);
		bwrite(c, w, sizeof(w));
		break; }
	case BR_DEAD_BINDER: {
		uint8_t w[4 + sizeof(binder_uintptr_t)];
		uint32_t d = BC_DEAD_BINDER_DONE;
		memcpy(w, &d, 4); memcpy(w + 4, p, sizeof(w) - 4);
		bwrite(c, w, sizeof(w));
		c->dead++;
		break; }
	case BR_TRANSACTION: {
		struct binder_transaction_data t;
		memcpy(&t, p, sizeof(t));
		c->on_txn(c, &t);
		break; }
	case BR_REPLY:
		memcpy(tr, p, sizeof(*tr));
		break;
	}
	return cmd;
}

static void sendt(struct ctx *c, uint32_t cmd, uint32_t handle, uint32_t code, uint32_t flags,
		  const void *d, size_t n, const binder_size_t *off, size_t noff, size_t sg)
{
	struct { uint32_t cmd; struct binder_transaction_data_sg t; } __attribute__((packed)) w;
	memset(&w, 0, sizeof(w));
	w.cmd = cmd;
	w.t.transaction_data.target.handle = handle;
	w.t.transaction_data.code = code;
	w.t.transaction_data.flags = flags | TF_ACCEPT_FDS;
	w.t.transaction_data.data_size = n;
	w.t.transaction_data.offsets_size = noff * sizeof(*off);
	w.t.transaction_data.data.ptr.buffer = U(d);
	w.t.transaction_data.data.ptr.offsets = U(off);
	w.t.buffers_size = sg;
	bwrite(c, &w, 4 + _IOC_SIZE(cmd));
}

static struct reply R;
static struct reply *call(struct ctx *c, uint32_t handle, uint32_t code, const void *d, size_t n,
			  const binder_size_t *off, size_t noff, size_t sg)
{
	struct binder_transaction_data tr;
	sendt(c, sg ? BC_TRANSACTION_SG : BC_TRANSACTION, handle, code, 0, d, n, off, noff, sg);
	memset(&R, 0, sizeof(R));
	for (;;) {
		uint32_t cmd = next(c, &tr);
		if (cmd == BR_REPLY) {
			MUST(tr.data_size <= sizeof(R.data));
			memcpy(R.data, P(tr.data.ptr.buffer), tr.data_size);
			R.len = tr.data_size;
			if (tr.offsets_size) {
				struct flat_binder_object *o = (void *)R.data;
				R.handle = o->handle;
				cmd32(c, BC_ACQUIRE, R.handle);
			}
			freebuf(c, tr.data.ptr.buffer);
		}
		if (cmd == BR_REPLY || cmd == BR_DEAD_REPLY || cmd == BR_FAILED_REPLY) {
			R.status = cmd;
			return &R;
		}
	}
}
static void answer(struct ctx *c, struct binder_transaction_data *tr, const void *d, size_t n,
		   const binder_size_t *off, size_t noff)
{
	sendt(c, BC_REPLY, 0, 0, 0, d, n, off, noff, 0);
	freebuf(c, tr->data.ptr.buffer);	/* after the reply: d may point into it */
}
static void enter_loop(struct ctx *c)
{
	uint32_t w = BC_ENTER_LOOPER;
	struct binder_transaction_data tr;
	bwrite(c, &w, 4);
	for (;;) next(c, &tr);
}
static struct flat_binder_object localobj(void *p)
{
	struct flat_binder_object o;
	memset(&o, 0, sizeof(o));
	o.hdr.type = BINDER_TYPE_BINDER;
	o.flags = 0x7f | FLAT_BINDER_FLAG_ACCEPTS_FDS;
	o.binder = U(p); o.cookie = U(p);
	return o;
}
static int countfds(void)
{
	DIR *d = opendir("/proc/self/fd");
	int n = 0;
	while (readdir(d)) n++;
	closedir(d);
	return n;
}

/* ---- context manager ---- */
static uint32_t svc;
static void mgr_txn(struct ctx *c, struct binder_transaction_data *tr)
{
	binder_size_t z = 0;
	if (tr->code == MGR_ADD) {
		struct flat_binder_object *o = P(tr->data.ptr.buffer);
		MUST(o->hdr.type == BINDER_TYPE_HANDLE);
		svc = o->handle;
		cmd32(c, BC_ACQUIRE, svc);
		answer(c, tr, "ok", 3, NULL, 0);
	} else {
		struct flat_binder_object o;
		memset(&o, 0, sizeof(o));
		o.hdr.type = BINDER_TYPE_HANDLE;
		o.handle = svc;
		answer(c, tr, &o, sizeof(o), &z, 1);
	}
}

/* ---- service ---- */
static int oneways;
static void svc_txn(struct ctx *c, struct binder_transaction_data *tr)
{
	uint8_t *d = P(tr->data.ptr.buffer), out[8192];
	binder_size_t *off = P(tr->data.ptr.offsets);
	int v = 0;
	size_t i;

	switch (tr->code) {
	case ECHO:
		for (i = 0; i < tr->data_size; i++) out[i] = d[i] ^ 0x5a;
		answer(c, tr, out, tr->data_size, NULL, 0);
		return;
	case CALLBACK: {
		struct flat_binder_object *o = (void *)d;
		struct reply *r;
		v = 41;
		r = call(c, o->handle, CB, &v, 4, NULL, 0, 0);
		memcpy(&v, r->data, 4);
		v = r->status == BR_REPLY ? v + 1 : -1;
		break; }
	case SENDFD: {
		struct binder_fd_object *o = (void *)d;
		v = o->hdr.type == BINDER_TYPE_FD && write(o->fd, "fd!", 3) == 3;
		close(o->fd);
		break; }
	case SLOW:
		MUST(write(started[1], "s", 1) == 1);
		usleep(300000);
		break;
	case SG: {
		struct binder_buffer_object *par = (void *)(d + off[0]), *ch = (void *)(d + off[1]);
		struct sgparent *sp = P(par->buffer);
		v = par->hdr.type == BINDER_TYPE_PTR && sp->child == ch->buffer &&
		    !strcmp(P(sp->child), "child data") && sp->nfds == 2;
		for (i = 0; i < 2; i++) {
			v = v && write(sp->fds[i], i ? "B" : "A", 1) == 1;
			close(sp->fds[i]);
		}
		break; }
	case DIE:
		_exit(0);
	case COUNTFD:
		v = countfds();
		break;
	case ONEWAY:
		oneways++;
		freebuf(c, tr->data.ptr.buffer);
		return;
	case GETONEWAY:
		v = oneways;
		break;
	}
	answer(c, tr, &v, 4, NULL, 0);
}

/* ---- client ---- */
static void cli_txn(struct ctx *c, struct binder_transaction_data *tr)
{
	int v;
	memcpy(&v, P(tr->data.ptr.buffer), 4);
	v++;
	answer(c, tr, &v, 4, NULL, 0);
}
static int ival(struct reply *r) { int v; memcpy(&v, r->data, 4); return r->status == BR_REPLY ? v : -1; }

static int echo_ok(struct ctx *c, uint32_t h, size_t n, int seed)
{
	static uint8_t b[8192];
	struct reply *r;
	size_t i;
	for (i = 0; i < n; i++) b[i] = seed + i * 7;
	r = call(c, h, ECHO, b, n, NULL, 0, 0);
	if (r->status != BR_REPLY || r->len != n) return 0;
	for (i = 0; i < n; i++) if (r->data[i] != (uint8_t)(b[i] ^ 0x5a)) return 0;
	return 1;
}
static uint32_t lookup(struct ctx *c)
{
	struct reply *r = call(c, 0, MGR_GET, "", 0, NULL, 0, 0);
	MUST(r->status == BR_REPLY && r->handle);
	return r->handle;
}

static int sg_call(struct ctx *c, uint32_t h, int fd0, int fd1, int bad)
{
	static char child[16] = "child data";
	struct sgparent sp = { 0, 2, { fd0, fd1 } };
	struct { struct binder_buffer_object par, ch; struct binder_fd_array_object fda;
		 struct flat_binder_object bad; } m;
	binder_size_t off[4] = { offsetof(typeof(m), par), offsetof(typeof(m), ch),
				 offsetof(typeof(m), fda), offsetof(typeof(m), bad) };
	struct reply *r;

	memset(&m, 0, sizeof(m));
	m.par.hdr.type = BINDER_TYPE_PTR;
	m.par.buffer = U(&sp); m.par.length = sizeof(sp);
	m.ch.hdr.type = BINDER_TYPE_PTR;
	m.ch.flags = BINDER_BUFFER_FLAG_HAS_PARENT;
	m.ch.buffer = U(child); m.ch.length = sizeof(child);
	m.ch.parent = 0; m.ch.parent_offset = offsetof(struct sgparent, child);
	m.fda.hdr.type = BINDER_TYPE_FDA;
	m.fda.num_fds = 2; m.fda.parent = 0;
	m.fda.parent_offset = offsetof(struct sgparent, fds);
	m.bad.hdr.type = 0x1234;
	r = call(c, h, SG, &m, bad ? sizeof(m) : offsetof(typeof(m), bad), off, bad ? 4 : 3,
		 ALIGN8(sizeof(sp)) + ALIGN8(sizeof(child)));
	return r->status == BR_REPLY ? ival(r) : r->status;
}

static pid_t spawn(const char *dev, int role);

static void client(const char *dev)
{
	struct ctx *c = copen(dev, cli_txn);
	uint32_t h = lookup(c);
	struct flat_binder_object o;
	struct binder_fd_object f;
	struct binder_transaction_data tr;
	binder_size_t z = 0, badoff = 4096;
	int p[2], q[2], i, n, st;
	char b[8] = "";
	pid_t k, w[5];

	CHECK(echo_ok(c, h, 0, 0) && echo_ok(c, h, 1, 1) && echo_ok(c, h, 8000, 2), "echo");

	o = localobj(c);
	CHECK((i = ival(call(c, h, CALLBACK, &o, sizeof(o), &z, 1, 0))) == 43, "callback got %d", i);

	MUST(!pipe(p) && !pipe(q));
	memset(&f, 0, sizeof(f));
	f.hdr.type = BINDER_TYPE_FD; f.fd = p[1];
	CHECK(ival(call(c, h, SENDFD, &f, sizeof(f), &z, 1, 0)) == 1, "send fd");
	CHECK(read(p[0], b, 3) == 3 && !memcmp(b, "fd!", 3), "data through passed fd");

	n = ival(call(c, h, COUNTFD, "", 0, NULL, 0, 0));
	CHECK((i = sg_call(c, h, p[1], q[1], 0)) == 1, "scatter-gather got %#x", i);
	CHECK(read(p[0], b, 1) == 1 && b[0] == 'A' && read(q[0], b, 1) == 1 && b[0] == 'B', "fd array");
	CHECK(sg_call(c, h, p[1], q[1], 1) == BR_FAILED_REPLY, "bad object must fail");
	CHECK(call(c, h, ECHO, b, 8, &badoff, 1, 0)->status == BR_FAILED_REPLY, "bad offset must fail");
	CHECK(call(c, 999, ECHO, b, 8, NULL, 0, 0)->status == BR_FAILED_REPLY, "bad handle must fail");
	i = ival(call(c, h, COUNTFD, "", 0, NULL, 0, 0));
	CHECK(i == n, "service fds %d -> %d after failures", n, i);

	for (i = 0; i < 200; i++) {
		sendt(c, BC_TRANSACTION, h, ONEWAY, TF_ONE_WAY, "x", 1, NULL, 0, 0);
		while (next(c, &tr) != BR_TRANSACTION_COMPLETE) ;
	}
	for (i = 0; i < 50 && ival(call(c, h, GETONEWAY, "", 0, NULL, 0, 0)) < 200; i++) usleep(20000);
	CHECK(ival(call(c, h, GETONEWAY, "", 0, NULL, 0, 0)) == 200, "one-way calls");

	/* kill a client in the middle of a call; the service must survive */
	for (i = 0; i < 5; i++) {
		fflush(stdout);
		if (!(k = fork())) {
			struct ctx *c2 = copen(dev, cli_txn);
			call(c2, lookup(c2), SLOW, "", 0, NULL, 0, 0);
			_exit(0);
		}
		MUST(read(started[0], b, 1) == 1);
		kill(k, SIGKILL); waitpid(k, &st, 0);
		CHECK(WIFSIGNALED(st), "client was not killed");
		CHECK(echo_ok(c, h, 100, i), "service after client kill");
	}

	/* a thread exits while epoll still watches it (the POLLFREE case) */
	for (i = 0; i < 20; i++) {
		struct ctx *c2 = copen(dev, cli_txn);
		struct epoll_event ev = { .events = EPOLLIN };
		int e = epoll_create1(0), dummy = 0;
		MUST(!epoll_ctl(e, EPOLL_CTL_ADD, c2->fd, &ev));
		CHECK(!ioctl(c2->fd, BINDER_THREAD_EXIT, &dummy), "thread exit");
		close(e); close(c2->fd); free(c2);
	}

	/* parallel callers, with the shrinker reclaiming Binder pages meanwhile */
	fflush(stdout);
	for (n = 0; n < 5; n++) if (!(w[n] = fork())) {
		struct ctx *c2;
		if (n == 4) {
			for (i = 0; i < 40; i++) {
				int d = open("/proc/sys/vm/drop_caches", O_WRONLY);
				MUST(write(d, "2", 1) == 1); close(d); usleep(10000);
			}
			_exit(0);
		}
		c2 = copen(dev, cli_txn); h = lookup(c2);
		for (i = 0; i < 400; i++) if (!echo_ok(c2, h, (i * 37) % 6000, i)) _exit(1);
		_exit(0);
	}
	for (n = 0; n < 5; n++) { waitpid(w[n], &st, 0); CHECK(st == 0, "worker %d status %#x", n, st); }

	/* service death: dead reply, notification, then failing calls */
	{
		struct { uint32_t cmd; struct binder_handle_cookie hc; } __attribute__((packed))
			d = { BC_REQUEST_DEATH_NOTIFICATION, { h, 0x1234 } };
		uint32_t enter = BC_ENTER_LOOPER;
		bwrite(c, &d, sizeof(d));
		/* this driver hands death notices only to registered looper threads */
		bwrite(c, &enter, sizeof(enter));
	}
	CHECK(call(c, h, DIE, "", 0, NULL, 0, 0)->status == BR_DEAD_REPLY, "dead reply");
	while (!c->dead) next(c, &tr);
	CHECK(c->dead == 1, "death notification");
	CHECK(call(c, h, ECHO, "", 0, NULL, 0, 0)->status == BR_DEAD_REPLY, "call to dead service");

	printf("  %s: %d checks, %d failed\n", dev, checks, failures);
	fflush(stdout);
	_exit(failures ? 1 : 0);
}

static pid_t spawn(const char *dev, int role)
{
	struct flat_binder_object o;
	binder_size_t z = 0;
	struct ctx *c;
	pid_t p;

	fflush(stdout);
	if ((p = fork())) return p;
	alarm(role == 2 ? 240 : 0);	/* a hang in the client becomes a failure */
	if (role == 2) client(dev);
	c = copen(dev, role ? svc_txn : mgr_txn);
	if (role == 0) {
		int zero = 0;
		MUST(!ioctl(c->fd, BINDER_SET_CONTEXT_MGR, &zero));
	} else {
		o = localobj(c);
		MUST(call(c, 0, MGR_ADD, &o, sizeof(o), &z, 1, 0)->status == BR_REPLY);
	}
	MUST(write(started[1], "r", 1) == 1);
	enter_loop(c);
	_exit(0);
}

static void dump(const char *path, int lines)
{
	char l[256];
	FILE *f = fopen(path, "r");
	if (!f) { printf("  cannot open %s\n", path); return; }
	while (lines-- && fgets(l, sizeof(l), f)) printf("  | %s", l);
	fclose(f);
}

int main(int argc, char **argv)
{
	static const char *dev[] = { "/dev/binder", "/dev/hwbinder", "/dev/vndbinder" };
	int i, bad = 0, st;
	char b;

	mkdir("/proc", 0755); mkdir("/dev", 0755); mkdir("/dbg", 0755);
	mount("proc", "/proc", "proc", 0, NULL);
	mount("devtmpfs", "/dev", "devtmpfs", 0, NULL);
	mount("debugfs", "/dbg", "debugfs", 0, NULL);
	i = open("/dev/console", O_RDWR);
	if (i >= 0) { dup2(i, 0); dup2(i, 1); dup2(i, 2); }
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (argc > 1 && !strcmp(argv[1], "selftest")) {
		/* the first ioctl on a mapped device runs the kernel's allocator self-test */
		struct binder_version v;
		int fd = open("/dev/binder", O_RDWR);
		puts("BINDER-SELFTEST start");
		if (fd < 0 || mmap(NULL, SELFTEST_MAPSZ, PROT_READ, MAP_PRIVATE, fd, 0) == MAP_FAILED ||
		    ioctl(fd, BINDER_VERSION, &v)) puts("BINDER-SELFTEST could not start");
		puts("BINDER-SELFTEST end (see the kernel's PASSED/FAILED line)");
		sleep(1);
		reboot(RB_POWER_OFF);
		reboot(RB_AUTOBOOT);
	}
	printf("BINDER-TEST start, built for protocol %d\n", BINDER_CURRENT_PROTOCOL_VERSION);
	for (i = 0; i < 3; i++) {
		struct binder_version v = { 0 };
		pid_t m, s, c;
		int fd = open(dev[i], O_RDWR);
		if (fd < 0) { printf("  FAIL no %s\n", dev[i]); bad++; continue; }
		if (ioctl(fd, BINDER_VERSION, &v) || v.protocol_version != BINDER_CURRENT_PROTOCOL_VERSION) {
			printf("  FAIL %s protocol %d\n", dev[i], (int)v.protocol_version); bad++;
		} else printf("  %s reports protocol %d\n", dev[i], (int)v.protocol_version);
		close(fd);
		MUST(!pipe(started));
		m = spawn(dev[i], 0); MUST(read(started[0], &b, 1) == 1);
		s = spawn(dev[i], 1); MUST(read(started[0], &b, 1) == 1);
		c = spawn(dev[i], 2);
		waitpid(c, &st, 0);
		if (st) { printf("  FAIL %s client status %#x\n", dev[i], st); bad++; }
		kill(s, SIGKILL); waitpid(s, NULL, 0);
		kill(m, SIGKILL); waitpid(m, NULL, 0);
		close(started[0]); close(started[1]);
	}
	sleep(1);
	puts("  Binder statistics after all processes ended:");
	dump("/dbg/binder/stats", 60);
	dump("/dbg/binder/state", 30);
	printf("BINDER-TEST %s\n", bad ? "FAILED" : "PASSED");
	fflush(stdout); sync();
	reboot(RB_POWER_OFF);
	reboot(RB_AUTOBOOT);
	for (;;) pause();
}
