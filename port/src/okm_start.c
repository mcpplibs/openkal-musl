/* Startup, and the thread pointer.
 *
 * Two of musl's own sources are replaced rather than redirected, and both for
 * the same reason: they are the two places where musl reads the shape of the
 * environment directly instead of asking the kernel for something.
 *
 *   src/env/__libc_start_main.c reads the auxiliary vector, which is a table
 *   the Linux kernel leaves above the environment strings on the initial
 *   stack. No other environment has one, and openkal supplies what the vector
 *   carried --- the arguments, the named values --- through openkal.env.
 *
 *   src/env/__init_tls.c reads the program's own ELF headers in order to build
 *   the thread-local storage image. openkal reports, through kal_task_props,
 *   that a started context already observes the toolchain's thread-local
 *   storage, so there is no image for this layer to build: musl needs one slot
 *   in it, and that slot is __okm_tp.
 *
 * Everything else musl does at startup is unchanged and runs from here.
 */
#include "okm.h"
#include "okm_opt.h"

#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "libc.h"
#include "pthread_impl.h"
#include "okm_stat.h"

/* The allocator's start, where the allocator has one (port/src/mimalloc
 * defines it); musl's own needs none. A weak definition rather than a weak
 * reference, which one object format of the three resolves only from a
 * library. The second is what the allocator does once the environment is
 * there, in a program started from a snapshot (0.27.0). */
__attribute__((__weak__)) hidden void __okm_malloc_init(void) {}
__attribute__((__weak__)) hidden void __okm_malloc_start(void) {}

/* THE SNAPSHOT'S RECORD (okm.h), which the image exports for its runner: zero
 * in every program not run from a snapshot or for one. */
__attribute__((__visibility__("default"), __used__)) struct okm_snapshot __okrun_snapshot;

void __okm_set_tp(uintptr_t value);

volatile int __thread_list_lock;

/* musl installs a thread pointer through this on Linux. Here the pointer is a
 * variable rather than a register, so installing it is an assignment; the
 * function reports success, and reporting success is what tells musl that this
 * environment can support more than one execution context. */
int __set_thread_area(void* p)
{
	__okm_set_tp((uintptr_t)p);
	return 0;
}

/* The storage the first context's descriptor occupies. musl allocates every
 * later one on the stack it maps for the context. */
static struct {
	uintptr_t dtv[2];
	struct pthread pt;
	void* space[8];
} builtin_tls[1];

void* __copy_tls(unsigned char* mem)
{
	/* The program's own thread-local variables are the toolchain's business,
	 * not this layer's: openkal requires that a started context observe them,
	 * so there is no image to copy. What remains is musl's own descriptor and
	 * the vector its accessors expect to find in front of it. */
	uintptr_t* dtv = (uintptr_t*)mem;
	dtv[0] = 0;
	dtv[1] = 0;
	mem += 2 * sizeof(uintptr_t);
	mem += -(uintptr_t)mem & (_Alignof(struct pthread) - 1);
	struct pthread* td = (struct pthread*)mem;
	memset(td, 0, sizeof *td);
	td->dtv = dtv;
	return td;
}

int __init_tp(void* p)
{
	pthread_t td = p;
	td->self = td;
	if (__set_thread_area(TP_ADJ(p)) < 0) return -1;
	libc.can_do_threads = 1;
	td->detach_state = DT_JOINABLE;
	td->tid = (int)OKM_CONTEXT_ID();
	if (td->tid == 0) td->tid = 1;
	td->locale = &libc.global_locale;
	td->robust_list.head = &td->robust_list.head;
	td->next = td->prev = td;
	return 0;
}

void __init_tls(size_t* aux)
{
	(void)aux;
	libc.tls_cnt = 0;
	libc.tls_head = 0;
	libc.tls_align = _Alignof(struct pthread) < 16 ? 16 : _Alignof(struct pthread);
	libc.tls_size = 2 * sizeof(uintptr_t) + sizeof(struct pthread) + libc.tls_align;
	if (__init_tp(__copy_tls((unsigned char*)builtin_tls)) < 0) {
		static const char m[] = "openkal-musl: the environment supplies no per-context storage\n";
		kal_abort(m, sizeof m - 1);
	}
}

/* --- the environment --------------------------------------------------------- */

extern char** __environ;

/* THE VECTORS ARE AS LONG AS WHAT THE PROGRAM WAS STARTED WITH (0.30.5). They
 * were arrays of 256 and 512 entries, and a program started with more was given
 * the first 255 arguments in `main' and the first 511 variables in `environ',
 * and nothing said so --- under openkal 0.26, whose start is bounded by the
 * system alone (clause 7.6). Measured through mcpplibs.os's tests over
 * openkal-platform 0.31.0 to 0.32.1: started with 2004 arguments, `main' was
 * given 255. Each is now allocated for its count; a program the environment
 * gives no memory for what it was started with ends, saying so. */
static char*  g_argv_none[1];
static char** g_argv = g_argv_none;
static int    g_argc;

static _Noreturn void okm_no_memory_for(const char* what)
{
	static const char head[] = "openkal-musl: no memory for the program's ";
	char m[sizeof head + 32];
	size_t n = 0;
	for (size_t i = 0; i + 1 < sizeof head; i++) m[n++] = head[i];
	for (size_t i = 0; what[i] && n + 2 < sizeof m; i++) m[n++] = what[i];
	m[n++] = '\n';
	kal_abort(m, n);
}

static char* dup_counted(const char* s, size_t n)
{
	char* p = kal_alloc(n + 1, 1);
	if (!p) return 0;
	for (size_t i = 0; i < n; i++) p[i] = s[i];
	p[n] = 0;
	return p;
}

/* The arguments and the named values are taken from openkal rather than from
 * the stack the program started on. It is the same information; the difference
 * is that every environment supplies it this way and only one supplies it the
 * other way. */
static void okm_take_args(void)
{
	/* EACH VALUE IS COPIED, AND THE LENGTH REPORTED IS THE VALUE'S OWN. It
	 * was answered with a pointer into the implementation's storage, which is
	 * meaningful only while the implementation shares this address space --- and
	 * this library is precisely the consumer that must not depend on which way
	 * it was reached. A capacity of zero asks for the length; asking twice is
	 * cheaper than a buffer that might be too small. */
	/* What a first taking copied stays allocated, and its vector: a
	 * constructor may hold a pointer to either (`__progname' is one). */
	const kal_uintptr argc = kal_env_arg_count();
	if (argc > (kal_uintptr)INT_MAX - 1) okm_no_memory_for("arguments");
	char** v = kal_alloc((argc + 1) * sizeof(char*), _Alignof(char*));
	if (!v) okm_no_memory_for("arguments");
	int n = 0;
	for (kal_uintptr i = 0; i < argc; i++) {
		const kal_intptr len = kal_env_arg(i, 0, 0);
		if (len < 0) break;
		char* p = kal_alloc((kal_uintptr)len + 1, 1);
		if (!p) okm_no_memory_for("arguments");
		if (kal_env_arg(i, p, (kal_uintptr)len) != len) { kal_free(p, (kal_uintptr)len + 1, 1); break; }
		p[len] = 0;
		v[n++] = p;
	}
	v[n] = 0;
	g_argv = v;
	g_argc = n;

	__progname = __progname_full = g_argc ? g_argv[0] : (char*)"";
	for (char* q = __progname_full; *q; q++) if (*q == '/') __progname = q + 1;
}

void __okm_init_env(void)
{
	okm_take_args();

	/* Enumeration answers a NAME, and the value is then looked up by it. Two
	 * small operations rather than one that answers both: the one that answered
	 * both needed two buffers, two capacities and two lengths, and its second
	 * half was the lookup written again. The set does not change while the
	 * program runs, so the index holds across the two calls. */
	int envc = 0;
	const kal_uintptr n = kal_env_var_count();
	if (n > (kal_uintptr)INT_MAX - 1) okm_no_memory_for("variables");
	char** envp = kal_alloc((n + 1) * sizeof(char*), _Alignof(char*));
	if (!envp) okm_no_memory_for("variables");
	for (kal_uintptr i = 0; i < n; i++) {
		const kal_intptr nlen = kal_env_var_at(i, 0, 0);
		if (nlen < 0) break;
		char* name = kal_alloc((kal_uintptr)nlen + 1, 1);
		if (!name) okm_no_memory_for("variables");
		if (kal_env_var_at(i, name, (kal_uintptr)nlen) != nlen) break;
		name[nlen] = 0;

		const kal_intptr vlen = kal_env_var(name, (kal_uintptr)nlen, 0, 0);
		const kal_uintptr have = vlen < 0 ? 0 : (kal_uintptr)vlen;
		char* p = kal_alloc((kal_uintptr)nlen + have + 2, 1);
		if (!p) okm_no_memory_for("variables");
		for (kal_intptr k = 0; k < nlen; k++) p[k] = name[k];
		p[nlen] = '=';
		if (have) kal_env_var(name, (kal_uintptr)nlen, p + nlen + 1, have);
		p[nlen + 1 + have] = 0;
		kal_free(name, (kal_uintptr)nlen + 1, 1);
		envp[envc++] = p;
	}
	envp[envc] = 0;
	__environ = envp;
}

char** __okm_argv(void) { return g_argv; }
int    __okm_argc(void) { return g_argc; }

/* --- the hand-over ----------------------------------------------------------- */

#if !defined(OKM_TARGET_PE)
static void dummy(void) { }
weak_alias(dummy, _init);
weak_alias(dummy, _fini);
#else
void _init(void);
void _fini(void);
#endif

extern weak hidden void (*const __init_array_start)(void), (*const __init_array_end)(void);

static void libc_start_init(void)
{
	/* On this object format _init runs the list the linker built, which is
	 * where this format puts what ELF puts in an array. Elsewhere the array is
	 * walked here and _init does nothing. The order is each format's own. */
	_init();
#if !defined(OKM_TARGET_PE)
	uintptr_t a = (uintptr_t)&__init_array_start;
	for (; a < (uintptr_t)&__init_array_end; a += sizeof(void (*)()))
		(*(void (**)(void))a)();
#endif
}

weak_alias(libc_start_init, __libc_start_init);

/* The name every C library uses for the hand-over from the object that
 * receives control to the library itself. The openkal implementation supplies
 * that object, because what it does --- finding the arguments, establishing
 * the thread pointer --- is a fact about the environment rather than about the
 * library.
 *
 * The arguments this function is given are ignored, and that is the point: an
 * environment whose entry point has no argument vector to pass calls it with
 * none, and the vector is obtained here from openkal.env either way. */
/* The auxiliary vector, which the Linux kernel leaves above the environment
 * strings and which no other environment has. musl reads three entries from
 * it, so three entries are supplied rather than the pointer being left null:
 * the allocator dereferences it without checking, which is correct of it,
 * because on the environment musl was written for the vector always exists.
 *
 * AT_RANDOM is the interesting one. openkal has no source of entropy and this
 * layer does not invent one: the bytes below are derived from the clock and
 * from the address of an object, which makes them unpredictable to a reader of
 * the source and not to an adversary. They are used for the allocator's
 * internal cookie and for the stack canary, and the README records that
 * neither is a security property on this port. */
static size_t        g_auxv[7];
static unsigned char g_random[16];

static void fill_random(void)
{
	kal_u64 x = kal_time_wall() ^ (kal_time_monotonic() * 6364136223846793005u);
	x ^= (kal_u64)(uintptr_t)&g_random;
	if (!x) x = 88172645463325252u;
	for (int i = 0; i < 16; i++) {
		x ^= x << 13; x ^= x >> 7; x ^= x << 17;
		g_random[i] = (unsigned char)(x >> 24);
	}
}

/* BRINGING THE LIBRARY UP, SEPARATED FROM BEING ENTERED — BECAUSE ON ONE
 * OBJECT FORMAT THOSE ARE NOT THE SAME MOMENT.
 *
 * On ELF this function runs from the entry point, before anything else, and
 * `__libc_start_init` then walks the constructors. The order is: library, then
 * constructors, then `main`.
 *
 * Mach-O INVERTS IT. The dynamic loader runs an image's constructors BEFORE
 * transferring control to its entry point, so a C++ runtime's static
 * initialisers execute while this library has not been initialised at all.
 * Measured 2026-08-23, an arm64 image built on Linux and run on a real Mac:
 *
 *     dyld: running initializer 0x…f3aa48 in openkal-same-source
 *       _GLOBAL__I_000100 → std::ios_base::Init::Init()
 *         → DoIOSInit::DoIOSInit()
 *           → init_stream<basic_istream, __stdinbuf<char>>(FILE*, …)
 *             → __stdinbuf<char>::__stdinbuf(FILE*, mbstate_t*)   ← EXC_BAD_ACCESS
 *
 * libc++ constructs its standard streams over this library's `stdin`, and at
 * that moment `okm_start` has not run.
 *
 * ⇒ So the bringing-up is a function of its own with a once guard, and the
 * platform that needs it earlier calls it earlier (`port/src/mach/`). Calling
 * it twice is not a hazard; calling it late is.
 *
 * NOT A LOCK. This runs before the thread layer exists — `__init_tls` is one
 * of the things it does — so a mutex here would be using what it is installing.
 * A plain flag is correct because there is exactly one execution context at
 * this point on every format: the loader has not started any, and neither have
 * we. */
static int g_libc_up;

/* THE PAGE THIS LIBRARY REPORTS: openkal's granularity as a floor (the
 * reason is in __okm_libc_init). */
static void take_page_size(void)
{
	kal_uintptr grain = kal_memory_granularity();
	if (grain < 4096) grain = 4096;
	else if (grain & (grain - 1)) {           /* not a power of two: round up */
		kal_uintptr p = 4096;
		while (p && p < grain) p <<= 1;
		grain = p ? p : 4096;
	}
	libc.page_size = grain;
}

/* WHAT A SNAPSHOT'S INITIALISERS BRING UP (0.27.0, okm.h): the page, the first
 * context's record, the descriptor table's memory and the allocator --- the
 * library's memory, and nothing the start supplies, which the runner making
 * the snapshot refuses. The rest is the second phase's. */
static void okm_libc_memory(void)
{
	take_page_size();
	g_auxv[0] = 6  /* AT_PAGESZ */; g_auxv[1] = libc.page_size;
	g_auxv[2] = 25 /* AT_RANDOM */; g_auxv[3] = (size_t)(uintptr_t)g_random;
	g_auxv[4] = 0;
	libc.auxv = g_auxv;
	__init_tls(0);
	okm_table_init_memory();
	__okm_malloc_init();
}

/* THE SECOND PHASE'S ENTRY, which the runner calls (openkal-image 0.4,
 * docs/snapshot.md).
 *
 * In a program started from a snapshot (phase 2): the context the initialisers
 * ran on becomes this one, and what the start supplies is taken --- randomness
 * and the stack's guard, the arguments and the named values, the streams and
 * the directories, the measurement --- and then the allocator's own. The
 * stack's guard changes here, so this function keeps none.
 *
 * In the runner making the snapshot (phase 1), once the initialisers have run:
 * what they did that a snapshot cannot hold is reported by asking for what the
 * start supplies, which that runner refuses. A named value set by an
 * initialiser is one: the start's whole set would replace it. */
__attribute__((__visibility__("default"), __no_stack_protector__)) void __okrun_snapshot_start(void)
{
	if (okm_sealing()) {
		if (__environ) (void)kal_env_var_count();
		return;
	}
	if (__okrun_snapshot.phase != 2) return;
	__okm_rebind_context((kal_uintptr)__okrun_snapshot.context);
	pthread_t td = __pthread_self();
	td->tid = (int)OKM_CONTEXT_ID();
	if (td->tid == 0) td->tid = 1;
	fill_random();
	__okm_init_env();
	__init_ssp(g_random);
	okm_table_init_streams();
	okm_trace_banner();
	__okm_prof_init();
	__okm_malloc_start();
}

/* A NAMED VALUE ASKED FOR WHILE A SNAPSHOT'S INITIALISERS RUN: asked of the
 * environment for that one name and kept, so that a second asking answers the
 * same storage. The runner making the snapshot answers with the program's own
 * value and records the name, and a start that would answer it otherwise does
 * not use the snapshot; what an initialiser kept of the answer is the
 * snapshot's memory, and holds the value the start has. */
static char* sealing_getenv(const char* name, size_t l)
{
	static struct { char* name; size_t len; char* value; } asked[64];
	static int count;
	for (int i = 0; i < count; i++)
		if (asked[i].len == l && !memcmp(asked[i].name, name, l)) return asked[i].value;
	const kal_intptr n = kal_env_var(name, l, 0, 0);
	char* value = 0;
	if (n >= 0 && (value = kal_alloc((kal_uintptr)n + 1, 1))) {
		if (kal_env_var(name, l, value, (kal_uintptr)n) != n) value[0] = 0;
		value[n] = 0;
	}
	char* kept = count < 64 ? kal_alloc(l + 1, 1) : 0;
	if (kept) {
		memcpy(kept, name, l);
		kept[l] = 0;
		asked[count].name = kept;
		asked[count].len = l;
		asked[count].value = value;
		count++;
	}
	return value;
}

/* A NAMED VALUE, as musl's getenv (src/env/getenv.c, which this replaces)
 * answers it, and while a snapshot's initialisers run, as sealing_getenv
 * does. */
char* getenv(const char* name)
{
	size_t l = __strchrnul(name, '=') - name;
	if (okm_sealing()) return l && !name[l] ? sealing_getenv(name, l) : 0;
	if (l && !name[l] && __environ)
		for (char** e = __environ; *e; e++)
			if (!strncmp(name, *e, l) && l[*e] == '=')
				return *e + l + 1;
	return 0;
}

/* THE STACK'S GUARD CHANGES HERE (__init_ssp), so this function keeps none: a
 * guard placed on entry would be compared with another on return. */
__attribute__((__no_stack_protector__)) void __okm_libc_init(void)
{
	if (g_libc_up) return;
	g_libc_up = 1;
	if (okm_sealing()) { okm_libc_memory(); return; }

	/* THE PAGE WAS FIXED WHEN THIS LIBRARY WAS BUILT AND IS NOW ASKED FOR.
	 *
	 * It was the constant 4096 here and again in the auxiliary vector below,
	 * and it is what this library reports as `sysconf(_SC_PAGESIZE)', what it
	 * rounds a mapping to, and what it reports as `st_blksize'. On a machine
	 * whose quantum is sixteen or sixty-four kilobytes --- which is what a
	 * binary that is distributed rather than built in place meets --- every one
	 * of those was wrong, and nothing reported it.
	 *
	 * openkal 0.9 carries the value because it is a property of the machine the
	 * program RUNS on and not of the machine it was built for. */
	/* AND IT IS NOT THE SAME QUANTITY AS THIS LIBRARY'S PAGE SIZE, WHICH
	 * IS WHAT ASSIGNING IT DIRECTLY ASSUMED.
	 *
	 * openkal's granularity is the coarsest quantum a caller must respect. An
	 * implementation for a machine with no memory management unit answers ONE,
	 * correctly: there is no page, and nothing needs rounding.
	 *
	 * `libc.page_size' is a different thing wearing the same name. This library
	 * rounds heap growth to it, reports it as `sysconf(_SC_PAGESIZE)' and as
	 * `st_blksize', and its allocator's arithmetic assumes a power of two no
	 * smaller than its own quantum. Given one, the allocator asked for
	 * one-byte extents and the program stopped inside the first allocation
	 * large enough to need a new one.
	 *
	 * MEASURED, AND ONLY ON THE MACHINE THAT ANSWERS THAT WAY. Over
	 * openkal-opensbi the same-source example printed three of its four lines
	 * and stopped --- containers, exceptions and unwinding all held, and the
	 * fourth line was the first to format a string. Over openkal-linux, whose
	 * answer is 4096, nothing was wrong.
	 *
	 * So this takes openkal's answer as a FLOOR TO RESPECT rather than as the
	 * value: at least what the machine requires, at least what this library
	 * requires, and a power of two because both assume one. */
	take_page_size();
	fill_random();
	g_auxv[0] = 6  /* AT_PAGESZ */; g_auxv[1] = libc.page_size;
	g_auxv[2] = 25 /* AT_RANDOM */; g_auxv[3] = (size_t)(uintptr_t)g_random;
	g_auxv[4] = 0;
	libc.auxv = g_auxv;

	__okm_init_env();
	__init_tls(0);
	__init_ssp(g_random);
	okm_table_init();

	/* AFTER THE ENVIRONMENT IS READABLE AND BEFORE THE PROGRAM RUNS. The
	 * banner asks openkal for a named value, so it cannot precede
	 * __okm_init_env; and it must precede main, because the question it
	 * answers -- which version is this -- is asked by a reader of the
	 * program's output, who cannot be sure the variable took effect if the
	 * only evidence is a report that may never be produced. */
	okm_trace_banner();

	/* The cells a measurement reads (okm_stat.h), before anything is counted,
	 * and then the allocator, if it is one that starts (port/src/mimalloc):
	 * after the environment is readable, because it reads its options there,
	 * and before any initialiser of the program can allocate on a second
	 * context. */
	__okm_prof_init();
	__okm_malloc_init();
}

int __libc_start_main(int (*main_fn)(int, char**, char**), int argc, char** argv,
                      void (*init_dummy)(), void (*fini_dummy)(), void (*ldso_dummy)())
{
	(void)argc; (void)argv; (void)init_dummy; (void)fini_dummy; (void)ldso_dummy;

	__okm_libc_init();
	/* THE ARGUMENTS, TAKEN AGAIN NOW THE PROGRAM IS ENTERED.
	 *
	 * Where the loader runs constructors before the entry (Mach-O), this
	 * library is brought up from a constructor of its own
	 * (port/src/mach/early_init.c), and the implementation records what the
	 * program was started with from a constructor of ITS own --- and the order
	 * among constructors is the order the linker loaded their objects in, which
	 * neither package decides. Measured on aarch64-macos: in mcppls, whose link
	 * loaded this library's object first, the arguments were taken before they
	 * were recorded, and `main` received an argc of 0. The entry is reached
	 * after the implementation recorded them. The named values are taken once:
	 * a constructor may already have changed them. */
	okm_take_args();

	__libc_start_init();
	exit(main_fn(g_argc, g_argv, __environ));
	return 0;
}
