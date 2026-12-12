# openkal-musl

musl 1.2.5 redirected onto [openkal](https://github.com/mcpplibs/openkal).

The specification claims that porting one C library causes the software above it
to run on every implementation. This package is that port, and it exists so that
the claim can be checked rather than repeated.

```toml
[dependencies]
openkal-musl = "0.30.6"
```

The package states compatible ranges for the packages beneath it: OpenKal ^0.26,
Linux ^0.27, macOS ^0.24, Windows ^0.23, FreeBSD ^0.2, UEFI ^0.12, DOS ^0.2,
OpenSBI ^0.10 and the image loader (openkal-ld) ^0.7. A target that
selects openkal-platform receives the exact versions of its version group; any
other build receives the newest compatible release, recorded in `mcpp.lock`.

> **Engine floor (mcpp 2026.11.2.1):** 0.26.0 embeds its allocator through a
> dependency edge's `embed` and `exclude` (mcpp's design of 2026-11-02, part 3
> §14.1), and states `mcpp = ">=2026.11.2.1"`: an older engine refuses the
> package with the release that builds it, rather than building a C library
> without an allocator.
>
> **Engine floor (mcpp 2026.9.18.3):** this version of this package declares
> `[c-abi]` (presents, data-model, wchar, builtins) and the engine
> realises it per compile unit. The probe that verifies the declaration
> matches what the compiler actually emitted needs the host-macro strip
> (`-U_WIN32` etc. on Windows hosts) and the freestanding
> `-fno-short-wchar` discipline — both shipped in `mcpp 2026.9.18.3`.
> Older engines silently misbuild this package on Windows × any target:
> the probe sees host contamination and reports mismatches the package
> does not have. Upgrade: `xlings install mcpp --force`.

It names no implementation and no platform: a C library is the one consumer that
must know which implementation it needs, so it declares that itself.

**That line is for a C program. A C++ program names the runtime instead, and
naming both is an error rather than a redundancy.**

`openkal-llvm-runtime` supplies libc++, libc++abi and libunwind configured for
this package, and it pins the version of this package **exactly** — a version
requirement here does not float up. So a program that names both gets neither:

```
error: dependency 'mcpplibs.openkal-musl' has irreconcilable versions:
  '0.10.0' requested by '<the program>'
  '0.9.0'  requested by 'mcpplibs.openkal-llvm-runtime@0.5.0'
```

⇒ A C++ program writes **one** line, and the C library arrives with it:

```toml
[dependencies]
openkal-llvm-runtime = "0.12.0"  # carries openkal-musl 0.16.0
```

Recorded here because it was got wrong by the people who maintain this
package: the consumer who reported openkal-linux#13 builds C++, and was told to
change the line above rather than this one. The version table below is what a
consumer needs to answer it without asking.

| this package | is carried by |
| --- | --- |
| 0.16.0 | `openkal-llvm-runtime = "0.12.0"` |
| 0.15.0 | `openkal-llvm-runtime = "0.11.0"` |
| 0.14.0 | `openkal-llvm-runtime = "0.10.0"` |
| 0.13.5 | `openkal-llvm-runtime = "0.9.6"`, `"0.9.7"` |
| 0.13.4 | `openkal-llvm-runtime = "0.9.5"` |
| 0.13.3 | `openkal-llvm-runtime = "0.9.4"` |
| 0.13.2 | `openkal-llvm-runtime = "0.9.3"` |
| 0.13.1 | `openkal-llvm-runtime = "0.9.2"` |
| 0.13.0 | `openkal-llvm-runtime = "0.9.0"` |
| 0.12.0 | `openkal-llvm-runtime = "0.8.0"` |
| 0.11.0 | `openkal-llvm-runtime = "0.7.0"` |
| 0.10.0 | `openkal-llvm-runtime = "0.6.0"` |
| 0.9.0 | `openkal-llvm-runtime = "0.5.0"` |
| 0.7.0 | `openkal-llvm-runtime = "0.4.0"` |
| 0.6.0 | `openkal-llvm-runtime = "0.3.1"` |

One further line is required for a C program, and the reason is worth stating
because it is not about openkal:

```toml
[build]
cxx_runtime = "host-coupled"
```

The build tool decides whether to embed a C++ runtime into the program, and on
one of the three systems its answer is to embed one and to run that runtime's
initialiser **first** --- before anything else in the image, including the entry
point. A program above this package carries no other runtime, so the C library
has not started at that moment; the embedded initialiser reaches it through a
guarded static and a mutex and finds nothing there, and the report names the
dereference rather than the ordering. `host-coupled' says that the build tool
embeds nothing: the system's own C++ runtime is named instead, and its
initialisers run inside it, on the facilities it was built against.

The decision belongs to the program because the build tool reads it from the
program. A dependency that declared it would be declaring it for itself.


## What 0.31.0 changes (openkal 0.27)

openkal 0.27 converges the surface (its `docs/model.md` is the model, `docs/migration/0.27.md` the
names), and this library follows it; what a program sees of the C library does not change.

- **Releases, streams and properties are the core's.** A file, a directory, a process and a pipe's end
  are released with `kal_close`, a file's stream is `kal_stream_of`, and every capability word is
  `kal_props(KAL_IFACE_*)` --- operations every implementation has, so `port/src/okm_opt.h` no longer
  imports them weakly or keeps a stand-in for an absent interface's release.
- **Sockets are `openkal.conn`** in its stream shape (`port/src/okm_net.c`): `connect` and `listen` reach
  an endpoint through a `struct kal_place`, `getpeername` and `getsockname` are `kal_conn_endpoint`.
  Still imported weakly: a backend without the interface makes `socket` answer `EAFNOSUPPORT`.
- **`pipe` is `kal_process_pipe`**, its ends released as owned streams.
- The implementations beneath are each the first written against 0.27: openkal-linux 0.28, -macos 0.25,
  -windows 0.24, -freebsd 0.3, -opensbi 0.11.

The sections below use the names of the openkal each version was written against.

## The C environment this package presents

A C library is the one layer that knows what a program built above it will
see: whether `_WIN32` is true, whether a `long` holds a pointer, how wide a
`L"..."` literal is. Since 0.15.0 this package states that environment
rather than leaving mcpp's target triple to imply it, in the manifest's
`[c-abi]` block:

```toml
[c-abi]
presents   = "posix"
data-model = "arch-default"
wchar      = 32
builtins   = "iso"
```

`presents = "posix"` means `__unix__` is defined and `_WIN32` and
`__MINGW32__` are not, **on every target this package builds for, Windows
included**. `data-model = "arch-default"` means musl's own answer for the
architecture — LP64 on every 64-bit target here. `wchar = 32` is musl's own
`wchar_t`. `builtins = "iso"` states that the compiler must not assume a
platform C library is present beneath this one; this package is the whole
of what a program built on it calls.

| target | machine code | data model | `wchar_t` | `_WIN32` |
| --- | --- | --- | --- | --- |
| Linux, macOS (x86_64, aarch64) | native | LP64 | 32-bit | not defined |
| bare metal (riscv64) | native | LP64 | 32-bit | not defined |
| Windows (x86_64) | PE, Win64, SEH — unchanged | LP64 | 32-bit | **not defined** |

**Before 0.15.0, Windows was the one target where this table's last three
columns disagreed with the rest** — LLP64 and a 16-bit `wchar_t`, the data
model and wide-character width the platform's own C runtime uses, which is
not the one musl or this port's other two targets use. musl/PATCHES.md
carried four patches to make that combination survive, and one of the costs
was stated in as many words: a program above this package that wrote
`L"..."` failed to compile on Windows, deliberately, because narrowing
musl's `wchar_t` to match would have converted a code point above U+FFFF to
the wrong value with nothing reporting it.

**That row is gone, not patched around.** This package now presents the
same environment on every target, Windows included, and the four patches
that existed only to make the old presentation survive are removed —
`musl/PATCHES.md` records what each did and why removing it is correct
rather than merely convenient. A wide-character literal compiles on Windows
now, as it does everywhere else, and a code point above U+FFFF round-trips
through it; `examples/c-abi` asserts this, together with the rest of the
table above, and runs on every CI row, the Windows one included.

**Two limits remain, and neither is about the C environment table above.**
Name resolution on Windows is still refused rather than guessed — see "on
Windows" among the absent facilities below — because it depends on a
nameserver list this port's filesystem layer cannot reach there, which
`presents = "posix"` does not change. And a C program that names this
package directly, without also naming `openkal-llvm-runtime`, still fails
to link on `x86_64-windows-gnu` for want of three compiler-rt builtins —
see the same table — because this package carries no builtins archive of
its own; that is a question `builtins = "iso"` states rather than answers,
and the answer is still `openkal-llvm-runtime`.

The engine does not trust this block: it compiles a probe translation unit
with the final flags for the target and checks `sizeof(long)`,
`__SIZEOF_WCHAR_T__` and whether `_WIN32` is defined against what is
declared here, and refuses the build if they disagree.

**On Windows, that declaration needs a Clang-based toolchain, and GCC/MinGW
cannot realize it, on any version, with no flag that changes this.** Stating
LP64 and no `_WIN32` for `x86_64-windows-*` is not merely a header choice:
mcpp realizes it by compiling with a substituted target triple (`clang
--target=x86_64-w64-windows-gnu … --target=x86_64-pc-cygwin -fno-short-wchar`,
in that order — the object format and calling convention come from the
first, the environment a translation unit sees from the second), which is a
mechanism only Clang's driver has. Plain `x86_64-w64-mingw32-gcc` has no
equivalent: its `long` is 32 bits on this target unconditionally —

```sh
$ x86_64-w64-mingw32-gcc -dM -E -x c /dev/null | grep __SIZEOF_LONG__
#define __SIZEOF_LONG__ 4
```

— because that is the Windows ABI itself, not a default GCC happens to
choose and a flag could override. A build that declares LP64 and hands GCC
that compiler gets a `uint64_t` that is actually 32 bits wide, silently,
everywhere this port's own sources or a program above it assume otherwise.
This is why CI carries no "windows, gcc" row: it would not be testing a
weaker configuration of this package, it would be testing a toolchain this
package's own declared environment cannot be realized on at all. A program
that builds this package for Windows needs `[toolchain] default =
"llvm@<version>"` (or the target-scoped form), and gets a compile-time
refusal from mcpp — not a silent 32-bit `long` — if it does not have one.

## What was changed, and what was not

musl reaches its kernel through seven inline functions declared once per
architecture. Replacing that one header is the whole of the redirection; the
1345 sources that make up the library are compiled unmodified.

`musl/PATCHES.md` lists the whole of what is not unmodified: **five patched
lines**, all of one kind — a machine word carried through a variable declared
`long`, which is not a machine word on one of the three targets — and **twelve
replaced sources**. Five of the twelve are replaced for the same reason: each
reads the shape of one particular environment rather than asking a kernel for
something.

| Source | What it reads directly | What replaces it |
| --- | --- | --- |
| `src/env/__libc_start_main.c` | the auxiliary vector Linux leaves on the initial stack | the arguments and named values, from `openkal.env` |
| `src/env/__init_tls.c` | the program's own ELF headers | nothing: openkal reports that a started context already observes thread-local storage |
| `src/thread/__set_thread_area.c` | the instruction that installs a thread pointer | an assignment to one variable |
| `src/thread/clone.c` | the system call that creates a thread | `kal_task_start` |
| `src/process/posix_spawn.c` | duplication of the calling image, then replacement | `kal_process_spawn`, which is the composite |

The other four were found by running rather than by reading: two carry a machine
word through a `long`, one refuses a working directory that does not begin with
a separator — correct on every system musl was written for, and not on one that
writes a volume first — and one walks the program headers of an image in a format
two of the three targets do not have.

The tenth is replaced because the fifth was. `src/process/posix_spawnp.c` does
not search a PATH itself: it hands `__execvpe` to `posix_spawn` to be run **in
the duplicate**, and this port has no duplicate to run it in, so the field was
read by nobody and a name without a separator was taken as a path. It reported
success for a program it had not started.

Four names have no C in musl to fall back on — `setjmp`, `longjmp`,
`sigsetjmp` and the cancellable system-call sequence. The first three are
supplied by one assembly file that assembles for every object format; the
fourth is a C function, because what it did that C could not do was issue a
system call from a known instruction, and there is no such instruction here.

The measurement that found those four was made by reading the contents of
musl's placeholder sources rather than checking that they exist. musl ships a
zero-byte `.c` for each so that its build system does not fail, so a count of
files answers "all thirty have a C version" and a count of bytes answers
"twenty-six do".

## What a program gets, and what it does not

Everything a C program ordinarily uses works, and `examples/posix` asserts it:
formatted output, the environment, an absolute working directory, files with
creation, positioning, truncation, enquiry and removal, buffered streams,
appending, directories with enumeration, renaming, both clocks, execution
contexts with contended mutexes, allocation and reallocation, and starting
another program and awaiting it.

Sockets, datagrams, readiness and the duplication of the calling image were in
the table below until openkal 0.8, and they are not there now. What changed is
the specification: `openkal.net`, `openkal.datagram`, `openkal.timeout` and
`openkal.space` gave this port the atoms it had been missing, and each of the
four is now composed above them rather than refused. `examples/net` and
`examples/subprocess` assert them, written against POSIX and naming no openkal
symbol.

**Every one of those four depends on what is beneath.** Clause 3 permits an
implementation to provide an interface in whole or not at all, and the four
interfaces are optional. Where a backend declines one, the routes that use it
report `ENOSYS` — the port takes a weak reference and tests it before calling,
so a program that never opens a socket links and runs above a backend that has
no network at all.

The following are absent, and each is refused rather than quietly accepted,
because a facility that reports success and does nothing is the one kind of
answer that leaves a program wrong without telling it.

**Since 0.17.0 this table has an executor.** `[c-abi-absent]` in `mcpp.toml`
states each facility and the SHAPE in which its absence reaches a program ---
`link` (the definition is not in the archive), `enosys` (it is, and reports
that it cannot act), `accepted-no-effect` (the call succeeds and part of what
it asked for is not done) --- and `tools/check-absent.sh` asserts every row
against the objects this package builds, in the direction that row states. A
`link` name that turned out to be defined, or an `enosys` name that turned out
to be missing, fails the build.

Prose alone had no executor, and it was contradicted once: before 0.16.0
`SIG_IGN` was accepted for every signal and installed for none, so a program
that asked not to be ended by the interrupt keystroke was told it had
succeeded and was ended by it. `accepted-no-effect` is that shape, and it is
named so that "how many of these are there" is a question with an answer.

`link` is the shape openkal's own capability model requires of an
implementation (SPEC 0.14 clause 6.1, which calls a run-time report of
unsupportedness a defect). The other two are departures from it, and a reader
counting them is reading the cost of presenting POSIX above an interface that
does not carry all of it.

**Two things this table says and the manifest cannot, stated rather than rounded
off.**

*A facility narrower than a name.* "A mode given at creation" is about an
ARGUMENT of `open` and `mkdir`, not about those calls: they do what they are
for and the mode is what is not applied. An entry keyed on `open` would say the
call is absent, which is false and worse than no entry.

*An absence that varies by target.* `fork` is composed here from
`openkal.space`, and the reference to it is weak: a backend that provides the
interface gets a working `fork`, and one that does not gets `ENOSYS`.
openkal-linux provides it; openkal-windows declines it, and its README gives
the reason --- constructing the copy out of `CreateProcessW` would be present,
would look like the operation, and would not produce a copy of the caller.
Every row of `[c-abi-absent]` is unconditional, so `fork` written as `enosys`
would be false on Linux and omitting it is silent on Windows; silence is the
lesser of the two, and the row returns when the schema carries `targets`.

| Absent | What a program observes | Why |
| --- | --- | --- |
| signal handlers | `sigaction` reports `ENOSYS` for any handler other than the default or ignore. **Since 0.16.0 a disposition is accepted only where it is the one already in effect**: `SIG_DFL` succeeds for every signal but `SIGPIPE`, `SIG_IGN` succeeds for `SIGPIPE` alone, and the enquiry reports `SIG_IGN` for `SIGPIPE` rather than a zeroed record | openkal has no asynchronous delivery. A handler that was accepted and could never run would be silently wrong; masking, which has nothing to mask, succeeds. Until 0.16.0 `SIG_IGN` was accepted for every signal and installed for none, so a program that asked not to be ended by the interrupt keystroke was told it had succeeded and was ended by it. `SIGPIPE` is the one disposition that is not the default, and not by accident: openkal requires a write to a stream whose far end is gone to report the condition rather than end the program, so an implementation beneath has already arranged that the signal does nothing. |
| a terminal's whole state | `tcgetattr` and `tcsetattr` carry line assembly, the echo, whether the environment reserves keystrokes, and **since 0.21.0 whether it alters what is typed** — the four positions openkal names. **`ICRNL`, `INLCR`, `IGNCR` and `ISTRIP` are one position** (`KAL_TERM_PASS_INPUT`, openkal 0.16): `cfmakeraw` clears all four, and the return key then arrives as `0x0d` and Ctrl+J as `0x0a`, as on the system's own C library; a program that leaves `ICRNL` on gets `0x0a` for both, as there too (mcpplibs/openkal#48). In raw mode without echo, a program that keeps `ICRNL` (or `ISTRIP`) is given that rewriting by this port rather than by the environment beneath, because the environments alter input differently when left to it — two rewrite the return key into a line feed, and the third delivers the return key unchanged and consumes Ctrl+J — and deliver the same bytes only when asked for none. Raw mode therefore reads the same bytes on every system, and on Windows the arrow and function keys arrive as the escape sequences a Unix terminal sends. **Since 0.16.0 they reach the terminal**: `TCGETS`, `TCSETS`/`TCSETSW`/`TCSETSF` and `TIOCGWINSZ` are performed through `openkal.terminal`, so `cfmakeraw` followed by `tcsetattr` puts the terminal into raw mode and the interrupt keystroke arrives as the byte `0x03`. What a program cannot change is everything the structure carries that openkal does not name: output post-processing (`OPOST`), the line speed, the control characters, `VMIN`/`VTIME`, and the draining the `W` and `F` forms ask for. A `tcsetattr` that alters one of them is accepted and that part has no effect --- measurably: a program in raw mode that writes a newline still gets a carriage return before it, where the same program above the system's own C library does not; `tcgetattr` reports the composition port/src/okm_syscall.c states | openkal's mode word has three positions and `struct termios` has four flag words and twenty characters. The three are the ones a program needs in order to read keystrokes; the rest are either the terminal's own (the speed, the characters) or output-side, and openkal names none of them. Until 0.16.0 `TCGETS` and `TIOCGWINSZ` reported success and wrote nothing into the caller's structure while `TCSETS` was refused, which is mcpplibs/openkal-musl#36. A program that wants a read to give up asks `kal_timeout_read`, which is where openkal states a bound upon waiting. |
| ~~a thread's stack size~~ | **honoured since 0.21.0** — `pthread_attr_setstacksize` gives the thread at least that size, and a thread that asks for nothing has 8 MiB, as above the host's own C library. **`pthread_attr_setstack` is refused**: `pthread_create` reports `EINVAL` | openkal 0.16 carries a least size (`kal_task_start_sized`) and the port passes the size musl recorded. Until 0.21.0 every thread ran on 256 KiB whatever it asked for, and the size asked for was mapped for a thread that never ran on it and committed in full: a thread asked to have 1 GiB raised the resident size by 1 GiB (mcpplibs/openkal-musl#48). A stack the caller supplies cannot be honoured, because the implementation beneath allocates the stack itself, and running the thread elsewhere while reporting success would give a program that keeps records of its region a region the thread never stood on. musl/PATCHES.md records the five lines of `pthread_create` this changed; `examples/stack-size` observes each. |
| ~~a stack's bounds~~ | **answered since 0.20.0** — `pthread_getattr_np` reports the region the CALLING thread is on, and refuses (`ENOSYS`) for any other thread | openkal 0.15 states where a running context stands (`kal_task_stack`), and the port answers from it. What musl computed was wrong in both directions: for the main thread it began at the auxiliary vector, which here is a static array, and for a thread it named the mapping `pthread_create` allocated, which `kal_task_start` supplies the stack instead of. The refusal remains for another thread, because a context can only be asked about itself — never a range composed for one this port cannot see. |
| memory protection | `mprotect` reports `ENOSYS` | openkal has no operation upon a mapping's protection. musl asks for a guard page below a thread's stack and proceeds without one when told this, so the honest answer is also the one it is prepared for. **The guard is the implementation's**: since 0.21.0 musl maps no stack for a thread, and the implementations beneath place one below the stack they allocate (256 KiB on Linux and macOS, the environment's own on Windows). |
| out-of-band data | `MSG_OOB`, `MSG_PEEK`, and `POLLPRI` are never reported and `recv` refuses the flags | openkal's transfer operations move bytes and have no second channel and no non-destructive read. |
| readiness *sets* | `epoll` is not built at all, so the link names it | a set held by the environment is a facility of one kernel rather than a capability. `poll` and `select` ask each descriptor in turn, which is what an interface without a set permits. |
| ~~symbolic links~~ | **answered since 0.7.0** — `symlink`, `readlink`, and `stat`/`lstat` telling the two questions apart | openkal 0.9 carries `kal_fs_link_create` and `kal_fs_link_read` as operations of `openkal.fs`, and `kal_fs_props` takes the directory, so this port asks whether the volume has such nodes before it uses them. Where it does not, the refusal is what the enquiry already said. |
| permission bits | `chmod`/`fchmodat` report `ENOSYS` for a request whose read or write bits differ from what `stat` already reports for the node; **since 0.14.0** a request that changes only the execute bits, to the one shape a class with a read bit can be given — all three set, or all three clear — succeeds and round-trips through `stat`. A request equal to the mode already reported always succeeds, even where the volume does not claim `KAL_FS_PROP_EXECUTABLE`, because nothing is then being asked of it. `fchmod` still reports `ENOSYS` unconditionally: this port keeps no name for an open file to hand `kal_fs_set_executable_at` | `kal_node_info` carries `writable` — one boolean, not a mode word — so the read and write bits this port can report are always the same across the three classes, and a request for anything else would report success for a mode `stat` does not then show, which is the shape this port exists to avoid. openkal 0.13 added `kal_fs_set_executable_at` for exactly the one bit this port *can* honestly change; SPEC.md clause 11 entry 6 states why it is a property of the node and not a permission. |
| the identity of a node | `st_dev` and `st_ino` are the implementation's answer where it has one, and **zero for both where it has none** | They were the constants 0 and 1, so every file compared equal to every other: `std::filesystem::equivalent` on two separately created files answered `true` **with no error**. openkal 0.9 carries an identity and reports whether it knows one; a caller must not read two zeroes as sameness, which is why nothing is invented for an implementation that cannot distinguish nodes. |
| ownership | `chown` reports `ENOSYS`; `stat` reports 1000 for both | as the row above: a capability-oriented environment has no principal for an owner to name. |
| a mode given at creation | `open(…, O_CREAT, 0600)` and `mkdir(path, 0700)` **succeed** and `stat` afterwards reports 0666 and 0777 | the row above, in the one place where it does not read as a refusal. openkal opens a file for a purpose and not for an audience, so the argument has nowhere to go. Refusing every mode but the one `stat` will report would refuse nearly every program; what a caller can rely on instead is stated below. |
| renaming with a flag | `renameat2` with `RENAME_NOREPLACE` renames only when the second name is free, the test and the rename one act, and reports `EEXIST` otherwise (`EINVAL` on a volume that cannot); **`RENAME_EXCHANGE`, `RENAME_WHITEOUT` and every other bit report `EINVAL`** (since 0.22.4) | openkal 0.17 carries `KAL_RENAME_NO_REPLACE` (`kal_fs_rename_flags`) and no exchange; an exchange composed above it would leave a moment in which one name is missing. Until 0.22.4 the flags word was not read: a `RENAME_NOREPLACE` rename replaced the name it was told to leave, and a `RENAME_EXCHANGE` moved the first file over the second and lost the second, both reported as success (found by mcpplibs.os 0.2.1's audit). `examples/posix` observes each answer. |
| processor clocks | `CLOCK_PROCESS_CPUTIME_ID` and `clock()` are the program's processor time (**since 0.22.0**; before, every clock but the wall clock was the monotonic one, and time asleep counted as work); `CLOCK_THREAD_CPUTIME_ID` reports `EINVAL` | openkal 0.17 reports a program's processor time in `kal_program_info` and has no context's own; a clock that answered with another quantity would be answered wrongly rather than refused. |
| entropy | `getrandom` reports `ENOSYS` where the backend declines `openkal.random` | openkal has no source of one to require, and this port does not invent one. The allocator's cookie and the stack canary are derived from the clock and from an address; neither is a security property here. |
| a signal delivered anywhere | `raise` and `kill` perform a signal's **default action** and nothing else: terminating signals end the program, ignored ones succeed, stopping ones report `ENOSYS`, and musl's own three (32, 33, 34) are refused, so `pthread_cancel` reports `ENOSYS` | there is no delivery, so there is no handler to reach; what remains of a signal is what it does when no handler exists. `abort` reaches `kal_abort`, which raises the signal on Linux and ends with a distinguished status elsewhere — a parent can tell an abnormal end from an ordinary one on every system. |
| an immediate answer about a started program | `waitpid(…, WNOHANG)` returns without the program having finished, but may wait up to one polling interval of the implementation beneath (one millisecond on Linux) | `kal_timeout_wait_process` takes a bound and openkal spells "no bound" as zero, so a caller that does not want to wait asks for the smallest bound there is. An environment rounds a bound up to what its clock can distinguish; a bound shorter than the clock is a promise no environment can keep. |
| closing a standard stream in a program being started | `posix_spawn_file_actions_addclose(&fa, 0…2)` makes the spawn report `ENOSYS`; above position two it is performed, because nothing there is inherited | openkal has no value meaning "no stream", and the value that looks like one — zero — means the opposite: the stream the caller has. Accepting the action and not performing it would hand a program the standard input its caller had just taken away. |
| starting a program upon a stream whose handle is zero | a caller that redirects its **output** onto its own standard input and then starts a program gets `ENOSYS` | `kal_spawn_streams` reserves zero for inheritance and `kal_stream` reserves nothing, so an implementation whose streams are the environment's own descriptors hands out zero for standard input. The two agree at position zero and cannot be told apart anywhere else. Reported upstream; refused here rather than answered wrongly. |
| ~~a version a program can read~~ | **answered since 0.9.0.** `uname`'s `release` field is this package's version, and `OPENKAL_MUSL_TRACE=enosys` names it on the error stream once per process before the program runs | It was the string literal `0.5.0` through every release after 0.5.0, so a program that asked was not left without an answer -- it was given a false one. It therefore MOVES AT EVERY RELEASE: nothing here or in musl reads it (`gethostname` and `getdomainname` are musl's only consumers of `uname` and both read `nodename`), but a program above it that compares the field against a fixed string will see it change. Through 0.29.6 `sysname` was `openkal`, so nothing read it as a kernel version; since 0.29.7 the hosted arrangement reports the system's name, and the section on `uname` below states what a reader of `release` then sees. |
| ~~**setting** the modification time of a directory~~ | **answered everywhere since 0.11.0.** 0.10.0 answered it only where the implementation could open a directory --- Linux and macOS could and Windows could not, because its `kal_fs_open` names `FILE_NON_DIRECTORY_FILE`. **Reading** it was never affected | 0.10.0 reached a directory's time by opening the directory for READING and stamping that, which worked and was **outside anything `fs.h` stated** --- there was no route to a directory's time at all. openkal 0.10 added `kal_fs_set_modified_at`, which takes a NAME, and every implementation answers it: the Windows one opens for the attribute alone, which reaches a directory where opening a FILE cannot. The divergence this row recorded was caused by a missing declaration, and it went away when the declaration arrived. |
| ~~a lock on a file~~ | **`fcntl(F_SETLK)` and `F_SETLKW` take a real lock since 0.11.0.** They used to answer 0 and do nothing, so **two programs took one exclusive lock and both were told they had it**. The holder is the **open file**, not the program: a SECOND open file of one name is refused here, where the older process-held form would have granted it and a library that opened one file twice would have destroyed its own lock. `F_GETLK` is still refused. **Since 0.24.0 `flock` and `F_OFD_SETLK`/`F_OFD_SETLKW` take the same lock**: their holder is the open file, which is the one `kal_fs_lock` states, so they are that call over the whole file and over a range; they answered ENOSYS and EINVAL, so a program that serialises on a lock file with either was refused outright. Unlike Linux, a `flock` and a `fcntl` lock upon one open file are one lock, the later converting the earlier | 0.10.0 refused all three and said the refusal was **temporary** in a way the permission row is not — every environment beneath openkal can lock a byte range and what was missing was a word. openkal 0.10 added `kal_fs_lock` with `KAL_FS_PROP_LOCKS`, and this is what that record said would happen. `F_GETLK` remains refused because it asks whether a lock **would** block without taking one, and openkal has no operation that answers a question without performing it — the absence clause 6.3 records for readiness. |
| whether a file may be executed | **Answered on both halves since openkal 0.13.** `access(path, X_OK)` and `stat`'s execute bits follow `KAL_INFO_EXECUTABLE` when the enquiry reports the position filled (a file, on a volume that claims `KAL_FS_PROP_EXECUTABLE`, since 0.14.0 also settable — see the row above). Where it does not, the two read the absence differently, as they did before 0.14.0: `stat` reports a file without execute bits, and `access(X_OK)` answers **yes**, so a program that asks before starting a name still attempts the start and is told the reason. A directory is reported traversable by both, and a `chmod` that would change a directory's execute bits reports `ENOSYS`. Starting a name that exists and cannot be run no longer ends the caller at 127 either: `posix_spawn` reports a reason and returns no pid — `ENOENT`, `EACCES`, `EISDIR`, and, since openkal 0.13's `kal_err_not_program`, **`ENOEXEC`** for a name that is there, may be started, and is not in a form this environment recognises | `kal_node_info` carried `writable` and no other permission before 0.13, so "it is there" was the whole of what this port could answer, and a start that could not happen was folded into `kal_err_io` — reporting a device failure when none occurred, and giving a C library above no way to map the failure back to `ENOEXEC`, which every environment this port targets has natively. **Versioned, because the three implementations did not move together.** openkal-linux has reported the reason for a start that did not happen since 0.8.0, and reports `kal_err_not_program` for it since 0.13.0. openkal-macos reported `kal_ok` and a handle for **every** name that could not be started — including one that does not exist at all — until 0.10.0; a program above an older openkal-macos still meets 127, indistinguishable from a program that ran and returned that status. openkal-windows fails synchronously in the caller (`CreateProcessW` needs no pipeline for it) and maps the condition to `kal_err_not_program` since 0.8.0. |
| descriptors above 2 crossing into a started program | a started program receives standard input, output and error and **nothing else**; a non-close-on-exec descriptor 4 is not there, and `fcntl(F_SETFD, 0)` upon one therefore changes nothing | `kal_spawn_streams` has exactly three positions and openkal has no general form for placing a stream at position *n*. `posix_spawn_file_actions_adddup2` above position two is already refused rather than accepted, so the two agree; only implicit inheritance is lost. A general form has been asked for. |
| ~~**the working directory a started program runs in**~~ | **answered since 0.12.0**, together with `posix_spawn_file_actions_addchdir_np` and `addfchdir_np`. openkal 0.11 gave `kal_spawn` a second directory — `base` resolves the program's NAME, `work` is where it RUNS — and a copy that called `chdir` carries its own into the `execve` it then performs. The rest of this row is what it said before | this one was silent, and it is the one a consumer is most likely to meet: the call reported success, the caller's own paths followed it, and only the started program disagreed. `kal_process_spawn`'s `base` is what the program's NAME resolves against, and resolving a name is not entering a directory — so naming a program and naming where it runs are two directories and openkal 0.10 carried one. It could not be composed here either: `chdir` in a copy before starting would need openkal to have an operation that moves a running program's working directory, and it deliberately has none. The route was a declaration rather than a composition, which is the same shape as the directory-time row above. | this one is silent, and it is the one a consumer is most likely to meet: the call reports success, the caller's own paths follow it, and only the started program disagrees. `kal_process_spawn`'s `base` is what the program's NAME resolves against, and resolving a name is not entering a directory — so naming a program and naming where it runs are two directories and openkal 0.10 carries one. It cannot be composed here either: `chdir` in a copy before starting would need openkal to have an operation that moves a running program's working directory, and it deliberately has none. A per-spawn form has been asked for; see `.agents/docs/2026-08-30-openkal-0.11-start-design.md`. |
| ~~**terminating what a started program itself started**~~ | **answered since 0.12.0 for the form that works**, which is `posix_spawn` with `POSIX_SPAWN_SETPGROUP` and a zero group: the started program forms a unit, what it starts inherits the unit, and `kill(-n)` upon the identifier `posix_spawn` returned reaches all of it — including a shell's backgrounded work, which is the case a timeout has to reach. `setpgid(0, 0)` in **this** program forms a unit too. Naming another program's group is still `EPERM`, and `setsid` is still `EPERM` | openkal 0.11 gave `kal_spawn` a `job`, which is where a unit is established: the caller says which unit, and the implementation performs the placement. What this costs is stated in the row below, because it is one composition and not a general gap. |
| **`fork(); setpgid(0, 0); exec …`** | the copy forms a unit and the original **cannot name it**, so `kill(-n)` from the original reports `ESRCH`. Use `posix_spawn` with `POSIX_SPAWN_SETPGROUP`, which is the row above | this is a property of the interface and not a shortfall of this port. A unit is named by a handle, openkal handles are built from an index into the holder's own table (clause 6.7), and nothing conveys one across a spawn (clause 11 entry 9) — so the unit the copy forms is the copy's, and the original never learns of it. **0.12.0 reached for the nearest unit it could name, which was its own**, and every negative identifier that matched no child therefore named the caller's group: an enquiry about a unit that did not exist was answered *yes*, and a signal aimed at one **ended the caller together with everything it led**. 0.13.0 answers `ESRCH` and `examples/subprocess` checks it. openkal 0.12 records the whole of it in clause 11 entry 9, so the next implementation meets it in the specification. |
| ~~how many processors there are~~ | **answered since 0.11.0.** `sched_getaffinity`, and therefore `std::thread::hardware_concurrency()` and `sysconf(_SC_NPROCESSORS_ONLN)`, report the real count | it used to be **silent**: a program sizing a pool of workers got one worker and no error. openkal 0.10 added `kal_task_parallelism`. Zero from that enquiry means *cannot say* and is reported here as a refusal rather than as a bitmap of one processor, because musl would read the latter as a fact this port had invented. |
| named pipes, a bidirectional pair | `mkfifo` and `socketpair` report `ENOSYS`. **`statvfs` (`std::filesystem::space`) is answered since 0.11.0; `link` and `linkat` since 0.29.0** | openkal has no operation for either. `kal_process_channel` is a pipe in one direction, so a bidirectional pair is not one of them. Volume capacity was in this row until openkal 0.10 added `kal_fs_capacity`, and hard links until openkal 0.25 added `kal_fs_hard_link`. |
| an alternate signal stack | `sigaltstack` reports `ENOSYS` since 0.10.0 | it used to report success and install nothing, and the enquiry that would have caught it answered 0 with a zeroed record. There are no signals here, so there is nothing for such a stack to be. |
| one C runtime and one C++ runtime per image | a static library compiled against the platform's own C runtime, or an object that runtime owns crossing the boundary — a `FILE*`, memory one side allocates and the other frees, `errno` — is not supported. Only handles and values may cross into a platform's own system interfaces | this package supplies the whole of a program's C library; a second one linked in beside it duplicates every piece of global state each keeps (the allocator's own arena, `errno`, locale) and the two do not agree about any of it. A vendor SDK distributed only as a static library built against another C runtime is `n/a` on this target — a design consequence and not a defect. openkal's own README states the same rule for every implementation built above it; the ecosystem design record (`.agents/docs/2026-09-17-openkal-ecosystem-cross-repo-design.md`, R1) states why it binds a package and not the specification. |
| a context a platform library creates | code reached from it has no C library state — no `errno`, no locale, no `pthread_self` — and must not rely on any, because none of it exists until `kal_task_start` builds it, and such a context was not built by it | musl's per-context state lives in thread-local storage this port's own thread start fills in. A callback from a platform's own thread pool, from COM, or from a framework's own callback thread (Windows, macOS's GCD) arrives on a context this library never started. A package reached this way confines such a callback to work that does not touch this library, or hands the work to a context of its own before it does (R2 of the design record above). |
| resolving a host name by name, on Windows | `getaddrinfo` reports `EAI_AGAIN`; a numeric address is unaffected | musl's resolver reads `/etc/resolv.conf` for a nameserver list, through this port's own filesystem layer. openkal defines no name resolution (SPEC.md clause 3.4, clause 11 item 5); the nameserver list is the environment's, and on Windows it is kept where this port cannot read it — there is no `/etc/resolv.conf` for any layer here to find. Answering with a guessed nameserver would be silently wrong, so this reports that the name could not be resolved rather than inventing one. A program that needs names on Windows supplies its own `resolv.conf` in a directory it was given (a preopen), or resolves by another means. Measured under Wine, `openkal-windows` 0.7.4 and this package's 0.13.5: `getaddrinfo("httpbin.org")` returns `-3` ("Try again") and no `resolv.conf` is present; the same program on Linux resolves the name and connects. |
| the compiler-rt builtins a C program needs, on `x86_64-windows-gnu` | a C program that names this package directly fails to link: `___chkstk_ms`, `__muldc3` and `__mulxc3` are undefined | this package supplies no C++ runtime and carries no builtins archive of its own. `openkal-llvm-runtime` builds compiler-rt for the target, and a C++ program names it for the runtime and receives these three along with everything else it provides; a C program that names only this package does not. Measured with mcpp 2026.9.17.2, including the fix for mcpp#662. Not addressed here: a C program on this target names `openkal-llvm-runtime` as well, or supplies the three symbols itself. |

**What carries confinement here, since a mode word does not.** A program that
writes "only I may read this" as a mode is stating it in a vocabulary this
environment does not have. What it does have is stronger and is not the
program's to weaken: a program reaches only the directories the environment
supplied it, and `port/src/okm_fd.c` states the rule — confinement is a property
of what was supplied, not of the program's cooperation. A caller with that
requirement expresses it by being started with fewer directories.

**The permission row is a decision and not an omission.** The alternative was
to ask the specification for a permission operation. It was declined: a FAT
volume, a UEFI system partition and a Windows access-control list do not share a
model, so an operation upon permissions is one that some resources of the
interface can never satisfy — which is what clause 6.4 excludes. Refusing here
and stating why is the answer; `.agents/docs` in the specification's repository
records the reasoning.

**And what to write instead, which a refusal by itself does not tell you.**
A program that means *only I may read this* is stating it in a vocabulary this
environment does not have: a permission presupposes an identity, and openkal
models no identity for one to name. This is not a gap peculiar to openkal — it is
where the whole capability family sits. WASI's `filestat` carries no mode, no
uid and no gid, and `path_open` takes no mode; what WASI *does* have,
`fs_rights_base`, attaches to a **handle** and not to a file, and its analogue
here is the flag word `open` already takes. Add a mode to that and you have
borrowed POSIX's shape without POSIX's subject.

openkal's clause 11 entry 6 gives the three answers, and they sort by whom you
are defending against rather than by mechanism:

| defending against | the answer |
| --- | --- |
| another part of the same program | the capability already does it — a handle not given cannot be reached |
| another user of the machine | **the party that STARTS the program**, through the preopens it supplies and withholds. In a capability system "make this file private" is not an operation upon the file; it is a property of the directory you were granted |
| a location you do not trust | encrypt the contents — where the location is untrusted no access control holds anyway |

**The consequence for porting.** Code that hardens itself with `chmod(0600)`
after creating a file — asking to change who may READ or WRITE it — should not
treat the refusal as a failure to create; the directory it was given is either
private already or was never going to be made so from inside.

**`access(X_OK)` is a different question, and openkal 0.13 answers it
separately from the paragraph above.** Whether a node may be started
presupposes no principal, the way `chmod(0600)` does: a volume that records it
records it once for the node, not once per class of caller, so it is a
property rather than a permission — SPEC.md clause 11 entry 6 states the
argument and why it holds for this position and fails for a mode word. That is
what `KAL_INFO_EXECUTABLE` and `kal_fs_set_executable_at` answer, and this
port's rows above state what a program built on it observes.

Two further boundaries are properties of the arrangement rather than omissions.

**Names that ascend are resolved here, not by the environment.** openkal refuses
a name containing `..`, because a program able to ascend from the directory it
was given would not be confined by having been given it. `/a/b/../c` is
therefore reduced to `/a/c` before openkal sees it, which is what the program
means in every case except one that passes through a symbolic link.

**`O_NOFOLLOW` is answered by an enquiry, not by an opening.** openkal states
that opening resolves and offers no form that declines to, deliberately: a
program that opens a link in order to read its bytes is asking what
`kal_fs_link_read` answers. So this port asks `kal_fs_info` with
`KAL_FS_NO_RESOLVE` first and reports `ELOOP` when the name is a link, which is
what POSIX says and what a caller passing the flag is distinguishing. Answering
`ENOENT` instead — which is what resolving a link to an absent target produces —
is a different answer to a different question, and libc++'s `remove_all` reads it
as "the entry has already gone" and leaves the tree standing.

**The tables are bounded.** A program may hold 1024 descriptors and 512 open
descriptions; beyond that it is told so. Allocating the tables instead would
place them on the allocator, and the allocator obtains its memory through them.

**And a program may have started 256 programs it has not waited for.** An
entry is taken when a program is started and released when it is waited for,
which is what a process table is; a program that never waits holds entries for
ever, and the next start reports `EAGAIN` — which is what POSIX says `fork`
does when the table is full. This bound is stated here because it was not, and
a caller that met it saw a failure on an operation with no evident relation to
the ones that caused it: measured, the sixty-fifth `posix_spawn` of a program
that waited for none, and of one that polled each once with `WNOHANG` and did
not come back.

**A start is bounded by the environment alone** (openkal 0.26, clause 7.6). Its
argument and environment vectors are as long as the caller's, and a start the
environment refuses for its size is `E2BIG`. Through 0.29 the port refused 512
entries itself, before the environment was asked, and reported the environment's
own refusal as `ENOSPC`: a compiler given 520 defines could not be started
(mcpp-community/mcpp#958).

## Asking which operation was missing

`ENOSYS` says that a facility is not here. It does not say which one, and until
0.6.0 the only way to find out was to read `port/src/okm_syscall.c` — which is
not a thing a consumer of a C library should have to do, and two rounds of
[openkal-linux#13](https://github.com/mcpplibs/openkal-linux/issues/13) were
spent on exactly that question.

    OPENKAL_MUSL_TRACE=enosys ./your-program

Each operation the dispatcher has no case for is then named on the standard
error stream, **once**, whatever the number of attempts:

    openkal-musl 0.10.0
    openkal-musl: no operation for system call 266

**The first line is the version, and it is printed whether or not anything is
missing.** That is the whole reason it exists. Before 0.9.0 a run in which
nothing was refused printed nothing at all, and three situations were then
indistinguishable: the version is right and no operation is absent, the variable
did not take effect, or this is not the binary the reader thinks it is. Two
rounds of [openkal-linux#13](https://github.com/mcpplibs/openkal-linux/issues/13)
were answered against the wrong version because of it.

A report pasted into an issue therefore carries its own provenance, and one
process contributes one such line — a program that starts another produces one
for each, and they must agree.

Four properties, each of them asserted in continuous integration because each
of the corresponding failures is quiet:

- **Nothing is reported unless the variable is set.** A diagnostic that appears
  by itself is one every program above this library has to explain to its users.
- **Once per operation.** A program that retries in a loop would otherwise bury
  the report in copies of itself, and a reader counting lines would conclude it
  happened once.
- **Only the operations that have no case.** `mprotect` and `rt_sigreturn`
  answer `ENOSYS` from cases of their own, each a decision with a reason
  recorded beside it. Reporting those would name a facility as missing that this
  port deliberately does not have, which is a different sentence.
- **The version named is the one in `mcpp.toml`.** It is read from the manifest
  by `build.mcpp` rather than written out a second time, and the workflow
  compares the printed line against the manifest. A version stated in two places
  agrees until one of them is edited.

The report is written to the stream directly rather than through this library's
own output, because what failed may be the operation that output was about to
perform.

## Where POSIX is rebuilt

Two structures live in `port/` that the specification forbids an
*implementation* to have: a table of descriptors, and a resolver of names.

That is the arrangement rather than a violation of it. Clause 7.1 excludes them
from an implementation because an implementation exists once per environment,
and a table required of every implementation is a compatibility layer written
as many times as there are environments. Here there is one of each, above the
boundary, shared by every environment — which is what the specification's
decomposition is for.

The measurement the specification asks for is the size of what exists only to
bridge a difference in shape:

| | lines |
| --- | --- |
| the system-call correspondence (`okm_syscall.c`) | 1703 |
| sockets and datagrams (`okm_net.c`) | 788 |
| descriptors and name resolution (`okm_fd.c`) | 512 |
| `setjmp` and its relatives (`okm_setjmp.S`) | 316 |
| how a second name is made (`port/include/features.h`) | 288 |
| startup and the thread pointer (`okm_start.c`) | 282 |
| readiness and bounded transfer (`okm_poll.c`) | 256 |
| execution contexts and the suspension primitive (`okm_thread.c`) | 203 |
| starting another program (`okm_spawn.c`) | 372 |
| where per-context state is kept (`okm_context.c`) | 162 |
| duplicating the calling image (`okm_fork.c`) | 166 |
| what two object formats do not provide (`okm_format.c`) | 105 |
| mapping, the working directory, program headers, the architecture seams, the one file each of two object formats needs | 398 |
| **total** | **5551** |

Against 1345 musl sources compiled unmodified. The ratio is the measurement: if
openkal's decomposition were wrong, the port layer would be where the difference
in shape accumulated, and it would grow rather than the library above it
shrinking. Between the first system and the third it grew by 800 lines, and
every one of those is about an object format or a naming convention rather than
about a kernel — which is the shape of the result rather than a qualification of
it.

**It grew by 2294 more when the socket, datagram, readiness and image-copying
routes were added, and that number deserves a reading rather than a footnote.**
Roughly half of it is comment; of the code, the largest single piece is the
state machine in `okm_net.c`, and what that machine bridges is one difference in
shape: BSD makes a socket first and decides what it is afterwards, and openkal
has no object between "nothing" and "a connection". The rest is the read-ahead
that answers a readiness enquiry, which exists because openkal deliberately has
no operation reporting whether a transfer would proceed (clause 6.3).

Both are shape and neither is environment. They are written once here and are
what every implementation of openkal is spared — which is the property the ratio
was measuring in the first place, and the growth does not change its direction.

## Verification

### A program that needs an INTERPRETER could not be started, and it was first blamed on the emulator

**Corrected in openkal-linux 0.12.0.** An earlier version of this section said
that an `aarch64` build measured through `qemu-user` could not start a program of
its own architecture, and that this was a property of the emulator. **That was
wrong**, and the way it was wrong is worth more than the fact:

- the symptom appeared only on `aarch64`, where *every* foreign binary needs the
  `binfmt_misc` interpreter, so *every* start failed at once;
- the release before it failed identically, which was read as "pre-existing,
  therefore not ours";
- a consumer's 108 tests passed on both architectures, which was read as "not
  reaching users".

⇒ Each of those was true. The conclusion drawn from them was not.

**What it actually was.** `execveat` with a directory descriptor and a relative
name gives the kernel the program's name as `/dev/fd/<dirfd>/<name>`. For an
ordinary executable that spelling never surfaces — the kernel holds the file open
already. For a program that needs an **interpreter** it does: the kernel starts
the interpreter and hands it that name *to open*, after the replacement, by which
time a close-on-exec descriptor is gone. The interpreter is told the file does
not exist.

Isolated in twenty lines of ordinary C, with nothing of openkal in it:

```
dirfd WITH O_CLOEXEC       execveat -> ENOENT
dirfd WITHOUT O_CLOEXEC    STARTED ok
```

**It was never about architecture.** Two kinds of program need an interpreter,
and both were refused on every system:

| program | needs an interpreter |
| --- | --- |
| a `#!` script | yes — on **every** architecture, including a plain x86_64 machine |
| a binary of another architecture, through `binfmt_misc` | yes — which is why `aarch64` showed it first |
| an ordinary native executable | no — which is why nothing else failed |

⇒ The emulator only made it *visible*. A consumer running shell scripts on real
`aarch64` hardware — or on x86_64 — met the same refusal. `examples/subprocess`
now starts a script the shell made executable, and asserts it runs.

`examples/wordcount` is an ordinary POSIX program whose source mentions nothing
of any of this. Its three counts are compared against the system's own `wc`,
which is an oracle this package did not produce; a program that merely produced
output would prove only that it produced output.

`examples/posix` makes 32 assertions, each written so that it can fail. The
three conditions `kal_fs_open` exists to express are observed by their effect
rather than by a return value: a truncation that did not happen leaves a longer
file, an exclusion that did not happen succeeds, and an append that did not
happen overwrites.

`examples/net` makes 35 over a listener, a connection and a pair of datagram
endpoints, all on the loopback address, and asks nothing of the network beyond
the machine it runs on.

`examples/subprocess` starts another program three ways — `fork`, `system`,
`popen`.

**Those two say what they expect on the command line rather than inferring
it.** `--fork` requires that duplicating the calling image work; `--no-fork`
requires that it be *refused*. An environment whose backend declines
`openkal.space` is not a failure, and an environment expected to provide it that
quietly does not IS one — a probe that accepted either answer could not tell
them apart, and the interesting failure is exactly the one it could not see.

`examples/identifiers` compiles rather than runs. It declares `hidden`, `weak`
and `weak_alias` as ordinary identifiers, which a program above this package
could not do until the internal overlay's macros were scoped to the overlay
(`mcpplibs/openkal-musl#13`). If any of the three is a macro again, the file does
not compile.

## Three object formats, and what each cost

| | |
| --- | --- |
| ELF | the reference case. musl gives almost every public name to a definition through a weak alias, and this format has weak aliases |
| PE | measured, with both toolchains: a weak symbol is **not a definition** there. The 289 aliases are made strongly, and the 46 names musl provides as placeholders for another source to replace are not made at all — which is decided by the name of the placeholder's target, so no site of musl's is edited |
| Mach-O | the compiler refuses the construct outright: *aliases are not supported on darwin*. The assembler's own directive makes the name instead, and the same placeholder list applies. Two further properties of that format are recorded in `musl/PATCHES.md`: a definition nothing else in the unit refers to is deleted before the assembler sees the name, and a section with no content has no atom and takes its symbols with it |

## Three operations expressed differently

Each is recorded in `musl/PATCHES.md` rather than left to be discovered.

**`fork` is composed here rather than required beneath.** `openkal.space` starts
a context in a *copy of the calling address space*, and stops there: the started
context begins at a function the caller names, not at the instruction the caller
was executing, because that is what can be stated in a C application binary
interface at all. `fork` returns twice, so the second half is this port's:
`setjmp` before the call, `longjmp` in the copy. The specification's own
`space.h` describes that composition and says in terms that it belongs above the
line, which is where it now is (`port/src/okm_fork.c`).

**An earlier version of this file said `fork` was absent and would stay
absent**, on the reading that clause 7.1 declines to duplicate an address space
*and its execution state*. Half of that is right: the clause declines the
**pair**. `openkal.space` supplies the first half by itself, and what was
missing was never an atom.

**`execve` is starting a program, waiting for it, and ending with its status.**
It is what every environment without the operation does, and two of the three
beneath openkal are such environments.

**This paragraph used to add that a caller cannot distinguish it. A caller
can, and saying otherwise is what kept anyone from looking.** Three differences
were known and `musl/PATCHES.md` states each. Two are now answered: a program
that cannot be started (**0.10.0** — the name is asked about first, so `execvp`
can search a PATH; and **openkal-linux 0.8.0**, which reports an exec that
failed, so a name that exists and cannot be run is refused too), and a `kill`
that reached the waiting copy rather than the program (**0.11.0** — openkal 0.10
added `kal_process_spawn_bound`, and `execve`, alone, asks for it). What remains
is the identifier the started program reports.

**A program named without a suffix** is tried with one environment's suffix
second, which is what every C library for that environment does. It is here
rather than beneath because openkal is deliberately literal about names: it
passes on the name it was given and does not know that a program is a kind of
file.

## A program on macOS exports nothing (0.30.6)

A program over this library on macOS is linked with `-no_exported_symbols`. The
link line's premise is that this object format binds every reference to the
library that defined it, so the system's `malloc` and this library's coexist; a
weak definition is the exception, coalesced by the loader across every image that
exports one. The program's C++ `operator new` (the run-time above this library)
became the one a system framework called: openkal-macos loads Security.framework
to ask whether the keychain is locked (`openkal.secret`, 0.24.3), the framework
sent a message through CoreAnalytics on a dispatch worker, and that thread
allocated through the program's `operator new` into this library's `malloc`, on a
thread this library never started --- the program ended in `__okm_get_tp`
(measured through mcpplibs.os's hosted tests on aarch64-macos). With nothing
exported, a system image binds within the system's libraries and the program's
calls are bound when it is linked. CI reads a program built on macOS for it.

## Every argument and every variable a program was started with (0.30.5)

`main` is given every argument the program was started with, and `environ` every
variable. The two vectors were arrays of 256 and 512 entries filled from openkal's
`kal_env_arg` and `kal_env_var_at`, and a program started with more was given the
first 255 arguments and the first 511 variables, and nothing said so --- under
openkal 0.26, whose start is bounded by the system alone (clause 7.6). It was found
through mcpplibs.os's tests over openkal-platform 0.31.0 to 0.32.1: a program
started with 2004 arguments was given 255, while openkal itself answered 2004.
Each vector is now allocated for its count (`port/src/okm_start.c`), and a program
the environment gives no memory for what it was started with ends with that reason,
where a string that could not be copied used to end the vector there.
`examples/vectors` starts itself through `posix_spawn` with a thousand of each, and
CI starts its ok image through the runner the same way.

## Nothing beyond the three streams (0.30.4)

`posix_spawn_file_actions_addclosefrom_np(&fa, 3)` starts a program that holds
standard input, output and error and no other descriptor, the meaning the word has
in the C libraries that define it. A start conveys the directories this program
holds (0.27.0) as descriptors past the three; a program of another environment ---
a compiler, a shell --- does not read them and passes them on to what it starts.
After the action the start conveys no grant list at all, so neither a descriptor
nor a variable naming one reaches the program, and its environment is the one it
was given. `lowfd` other than 3 is `ENOSYS`: at or below two it would close a
standard position, which `addclose` already refuses, and above three it would keep
some grants and not others by a position no caller can name. The default does not
change: a program started without the action receives the directories, so an
openkal program started by a confined one is no less confined. `examples/grants`
starts `/bin/ls` and `/usr/bin/env` both ways.

## The system `uname` reports (0.29.7)

Built over a system's implementation (the hosted arrangement), `uname` reports
in `sysname` the system the program runs on, in that system's own spelling:
`Linux`, `FreeBSD`, `Darwin`, and, for systems with no `uname` of their own,
`Windows_NT`, `UEFI` and `MS-DOS`. It reported `openkal` on every system, so a
program that branched on the system's name took the wrong branch on FreeBSD. An
ok image reports `openkal`, since it runs on whichever system loads it. The
build program states the name from `MCPP_TARGET_OS` (`OKM_SYSNAME`); the posix
probe checks it on every row.

`release` remains this package's version. A program that reads it as a Linux
kernel version under `Linux` therefore sees 0.x, older than any kernel the
implementation runs on, and leaves off a facility it would enable from a version
onwards. That is the safe direction of the error.

## i386 (0.29.5)

**The target `i686-linux-musl`** (openkal 0.25.1, clause 5.5; openkal-linux
0.26.2). musl's `arch/i386` is vendored from 1.2.5 without `PAGESIZE`, and its
generated headers are `musl-generated/i386`. musl's `time_t` and `off_t` are
sixty-four bits there and its word is thirty-two, so three things changed in the
port:

- **The argument word is sixty-four bits** (`port/include/syscall_arch.h`) wherever
  `long` is narrower than that. A position or a size passed whole reaches the
  dispatcher whole; musl's public `syscall()` reads its arguments at the width
  they were passed and widens them (musl/PATCHES.md).
- **A time is read at the width its number states** (`okm_wide`). musl passes a
  time under the old numbers as two words whenever it fits and under the
  `_time64` numbers otherwise; a 20 ms sleep read in the wrong width slept for
  sixteen billion seconds. `clock_gettime` of a clock other than the two read
  directly asks the `_time64` number, whose record is musl's `struct timespec`.
- **The thirty-two bit table's forms of the calls are answered**: `_llseek`,
  `mmap2` (a position in pages), `truncate64`, `fstat64`, `fcntl64`, the
  `getuid32` family, `_newselect`; the futex bound is read only for a wait.

`setjmp` saves the six registers i386 preserves. Measured with openkal-linux
0.26.3 and openkal-llvm-runtime 0.20.2: a C program (a file past 4 GiB, threads,
the clocks, `posix_spawn`) and a C++23 program (`import std`, exceptions,
`std::jthread`, `std::format`, file streams); the examples `posix`, `link-stubs`,
`threads-cxx`, `threads-detached`, `stack-bounds`, `mmap`, `long-names`, `locks`,
`grants`, `process-identity`, `malloc-threads`, `strings`, `subprocess`
(Linux's arguments) and `net` with no failure, and `wordcount` agreeing with
`wc`.

**The i386 ok image (0.29.6)**, `i686-openkal` (openkal-platform 0.28.0,
openkal-image 0.6.3), is the image arrangement of `port/src/image` over the same
`arch/i386`. Its triple, `i386-unknown-none-elf`, has `int` as `wint_t`, so its
generated headers are `musl-generated/i386-none`. That record is shared with the
DOS row; the `alltypes.h` record of `musl-generated/i386` (Linux's `long`) was
not used. Measured: a C++23 image with `import std`, an exception across a frame
and `getenv` runs under an okrun built for `i686-linux-musl` on x86_64 Linux.

## A program's identifier, and its claim on the processors (0.24.0)

**`getpid` is the identifier the environment gives the program** (`kal_process_info`,
openkal 0.17). It was 1 in every program, so an identifier one program wrote where
another would read it --- a lock file's owner --- named the reader, and a lock
whose owner had died was never broken. A started program's identifier is the
environment's too, and a copy made by `fork` asks for its own. `kill(pid, 0)`,
`getsid` and `getpgid` of a program this one did not start ask openkal whether it
runs (`kal_process_open_id`); a signal to one is `EPERM`. Where the environment
cannot say, the numbers this library assigns are the answer, as before.

**The scheduling policies are a context's claim** (`kal_task_set_priority`,
openkal 0.19): `SCHED_OTHER`, `SCHED_BATCH` and `SCHED_IDLE` through
`pthread_setschedparam` and `sched_setscheduler`, and a nice value through
`setpriority` (zero, positive, 19). A real-time policy is `EPERM`; another
thread's policy is `EPERM`, because openkal sets the calling context's claim
only; a raise the environment refuses is `EACCES`.

**Each context's state is found through `kal_task_current`** --- `errno`, the
thread pointer, thread-specific data, and in an ok image every thread-local
variable, which is emulated --- so its cost is paid at every such access. 0.24.1
is built over openkal-macos 0.17.1, whose answer no longer costs a system call
(1.58 million calls in one `clangd --check`; clangd.okb on macOS arm64 had been
1.25 to 1.9 times slower than the native clangd, and as fast on Linux).

## Threads allocate together, and strings are compared a word at a time (0.25.0)

**Each thread keeps the small slots it frees** (the size classes up to 2032
bytes, at most sixteen of each) and takes them back without mallocng's lock; a
thread with none claims eight at once under one acquisition of the lock, and an
ending thread gives its slots back. mallocng served every allocation under its
one lock, so threads that allocate together ran one at a time: in an ok image a
malloc and free cost 38.5 ns on one thread and 521 ns on each of four, and
clangd.okb used less than one of four processors where the native clangd used
three. With the caches: 31 ns on one thread, 61 ns on each of four. A slot in a
cache is one mallocng counts as in use and whose bytes are the ones its own
`free` leaves, so taking it back is mallocng's reuse of a freed slot; a program
with one thread is served exactly as before. `musl/PATCHES.md` records the lines
this needs in mallocng and in the thread's record (`port/src/mallocng/okm_malloc_tc.c`).

**`memcmp` compares eight bytes at a time and `strlen` sixteen** (SSE2 on
x86_64; a word at a time, from the aligned word, elsewhere), where musl's own
compare a byte at a time; the two took 14 % of clangd.okb's time, most of it
matching command-line options. Every load is aligned to its size, so none
reaches a page the string does not (`port/src/okm_string.c`).

## The directories a hosted program was granted, on macOS (0.27.1)

Over openkal-macos 0.21.3. On that format initialisers run in link order, and
this library's own (`port/src/mach/early_init.c`), which reads the program's
directories, ran before the implementation had recorded the program's
environment where the hosted arrangement links this library ahead of it: a
program started with grants read the implementation's defaults instead, the
whole file system writable. The implementation now takes the environment from
the loader's record when it is asked first. Nothing in this library changes.

## The null device, a resolved name, and an image at its base (0.27.0)

`/dev/null` is this library's name on every environment, including one whose
preopens are volumes and hold no such file, and one whose program was granted
only some directories. Opening it gives a descriptor of the null device: a read
reports the end of input, a write is accepted in full, `fstat` and `stat` report a
character device (Linux's numbers, 1 and 3), `lseek` reports 0, `isatty` is false,
and `poll` reports it ready. A started program is given the environment's own
device at a position --- through a file action that opens `/dev/null`, and through
a descriptor of it duplicated there or held at the position by the caller --- as
`KAL_SPAWN_NULL_IN`, `_OUT` or `_ERR` (openkal 0.22, clause 7.15). An
implementation before openkal 0.22 does not claim the flags, and is given the
environment's file of that name where one is reachable, as before.

LLVM starts every program whose output it discards this way, and a language
server run as an image on Windows could start none of its module workers before:
the C library looked for the name among the volumes. `examples/subprocess`
observes each part above.

**The compiler's runtime on PE under clang is the graph's, and is required.**
The link names no runtime (`-nostdlib`); under GCC `build.mcpp` names GCC's own,
and under clang the routines a compiler emits calls to --- a stack probe, a
complex multiply --- are compiler-rt's, which `openkal-llvm-runtime` builds for
the target (the platform's hosted arrangement brings it). The manifest states it
as `[target.'cfg(all(windows, compiler = "llvm"))'] requires =
["mcpp:compiler-runtime=compiler-rt"]`, so a graph without it is refused before
anything is compiled, naming the layer, rather than failing at the link with
`___chkstk_ms` undefined. mcpp checks a requirement a layer decides from
2026.11.3.1.

**`realpath` asks the environment for the whole name** (openkal 0.23,
`kal_fs_resolved_name`), where musl asked of each component whether it is a
link: in a language server's session, 872 000 enquiries where the program of the
environment made 353 000. A name with a `.` or `..` component or a separator at
the end, an operation returning `kal_err_not_supported`, and a runner of openkal
0.22 (the name is referenced weakly) are answered by musl's walk as before;
`/dev/null` is answered with itself (`port/src/okm_realpath.c`, `musl/PATCHES.md`).
From 0.27.6 the port calls the optional operation directly, without a separate
directory-property enquiry. It preserves the operation's errors and still
resolves each name; it does not cache a path's answer.

**An image's `dlopen` places it at its base** where the image states one and the
implementation places memory where it is asked (`kal_exec_alloc_at`, weakly);
the image loader is libokld of openkal-image 0.4.3 (openkal-musl 0.27.3).
The Linux implementation is openkal-linux 0.24.1, which requires Landlock ABI 3
before claiming confinement of read-only grants and uses atomic accesses for
its ABI probe cache. The C library's own implementation is unchanged.

**A snapshot of an image's initialisers** (openkal-image 0.4.0,
`docs/snapshot.md` there): the library takes part, exporting the record
`__okrun_snapshot` and the entry `__okrun_snapshot_start`. While a runner runs
the initialisers for a snapshot (phase 1) the library brings up its memory and
nothing else --- the page, the first context's record, the descriptor table's
memory, the allocator --- and a named value read then is asked of the
environment for that one name and kept, which the runner records and compares
at every start. A start from the snapshot (phase 2) makes the snapshot's context
record its own context's, takes the arguments, the named values, the streams and
the directories, randomness and the stack's guard, and lets mimalloc draw its
randomness again; memory within the snapshot's arena is never given back to the
environment, which did not give it. A named value an initialiser set is reported
in phase 1 as what a snapshot cannot hold (`port/src/okm_start.c`, `okm.h`).

**A program gives on the directories it holds.** `posix_spawn` grants a started
program each of this program's directories, as the handles it holds --- whose
rights an implementation passes with them (openkal 0.23, `kal_fs_dir_attenuate`)
--- under their own names, the directory it runs in first, where the
implementation claims `KAL_PROCESS_PROP_GRANT_DIR`. A start that named none was
given the implementation's defaults, the whole file system, so a program given
read-only directories started programs that could write anywhere.
`examples/grants` observes it; the control (the grants left out) writes.

**A name beneath a volume is compared as its environment compares it.** On a
system whose absolute names begin with a volume (`C:`), a name is matched with
the directories the program holds without regard to case and with either
separator: an editor names `c:\Users\...` where the directory is `C:` or
`C:/Users/...`, and such a name reached none of them. `examples/image-names`
writes a file under one spelling and reads it under the other, as an image on
Windows.

**A held directory with less, at the program's request** (`<okm_preopen.h>`).
`okm_preopen_attenuate(name, flags, record)` replaces a directory the program
holds with the handle `kal_fs_dir_attenuate` derives from it --- read-only,
unchanging, recorded --- so that the names the program passes to `open`,
`stat` and the rest reach it; with `KAL_DIR_RECORDED` the record is opened for
appending before the directory has less and held until the program ends. A
language server's module worker records what it reaches of its directories so
that its caller can tell a header since added earlier on the search path
(mcppls-clangd). `examples/grants` observes an absent name asked about and a
file read in a started program's record.

**mimalloc's options from one pass.** mimalloc asks for each of its options by
name; the named values are now searched once for any `MIMALLOC_` name, and a
program that sets none is answered without a pass for each option.

**What the allocator keeps follows the program's resource preference** (openkal
0.23, `kal_env_resources`): memory a heap no longer uses is given back after
mimalloc's own delay (10 ms) when balanced, after a second for performance, and
at once for economy --- a default, which `MIMALLOC_PURGE_DELAY` states otherwise.

**The descriptor table is not written at the start.** A description's fields are
set when it is bound; writing all 1 024 at the start made the table's 340 KiB
resident before the first instruction, 85 of a language server's worker's 530
page faults.

## The image loader of openkal-image 0.3.1 (0.26.1)

An image's `dlopen` uses libokld of openkal-image 0.3.1, the release openkal-platform 0.21.1 names
(an okb member whose admission was remembered is admitted without reading it); nothing else changes.

## The allocator is mimalloc, memory is a region, and nothing waits by spinning (0.26.0)

**Two allocators, exactly one selected.** The default feature `malloc-mimalloc`
is mimalloc 3.6.1, and `malloc-mallocng` is musl's own with 0.25.0's per-thread
cache. mimalloc is not vendored: it is the index's `compat.mimalloc`, embedded
(`embed = true`) --- its sources as its description selects them are compiled
into this library with this library's flags, less `src/prim/prim.c`, the file
that chooses an operating system's primitives. `port/src/mimalloc` supplies those
primitives on openkal and the C library's allocation names over mimalloc. No
patch is applied to mimalloc; its configuration is three macros in the manifest:

| Macro | Why |
|---|---|
| `MI_TLS_MODEL_PTHREADS` | a thread's heap is found through a key of the thread's record, where this library keeps every per-thread value; the other models read a thread-local variable or a register this port does not own (`port/include/pthread_arch.h`) |
| `MI_PRIM_THREAD_ID`, `MI_NO_THREAD_POINTER` | a thread's identity is its record, for the same reason |
| `MI_PROFILE=0` | mimalloc's heap profiler writes files through a system's module list; a program on openkal is measured by okprof |

A thread's heap is given back through a key destructor, which musl runs when the
thread ends. A program that selects musl's allocator writes
`openkal-musl = { version = "0.26.0", default-features = false, features = ["posix", "image-builtins", "malloc-mallocng"] }`;
both selected, or neither, stops the build at `port/src/okm_malloc_choice.c` with
that spelling. `openkal-llvm-runtime`, which depends on this package without its
default features, names `malloc-mimalloc` itself.

**Anonymous memory is a region** (`openkal.region`, openkal 0.20;
`port/src/okm_region.c`). A mapping is a range reserved and backed at once,
which reads as zero without this library writing to it --- 0.25.0 obtained it
with `kal_alloc` and wrote a zero to every byte. `munmap` of a whole mapping
releases it; `MADV_FREE` lets a part's contents go (`kal_region_discard`), and
`MADV_DONTNEED` returns a part's backing and backs it again, after which it reads
as zero. One environment releases a reservation only whole, so `munmap` of a part
returns that part's backing and keeps its addresses until the whole is unmapped.
mimalloc's own memory is regions as well, reserved at the alignment it asks for.
Where the implementation provides no regions, memory is `kal_alloc`, as before.

**Positional transfers take no lock.** `pread`, `pwrite`, `preadv` and `pwritev`
are `kal_fs_read_at` and `kal_fs_write_at` (openkal 0.20): one call each, the
position neither used nor moved. Under a loader whose implementation predates
0.20 the names are null and the transfer is made of the position, as before.

**The descriptor table's lock is waited for, not spun on, and the environment is
asked outside it.** A context that finds the lock held sleeps on its word
(`kal_task_wait`); `open` opens the file before it takes the lock to give it a
descriptor, and what a `close` releases is closed after the lock is released, by
the context that closed it.

**Eight string and memory functions use the processor's vectors**: `memcpy`,
`memmove`, `memset`, `memcmp`, `memchr`, `strlen`, `strchr` and `strcmp`
(`port/src/okm_string.c`). On x86_64 the 32-byte (AVX2) or 16-byte (SSE2)
functions are chosen once, at the first call; AArch64 uses 16-byte (NEON) ones;
other processors go a word at a time. A short length is handled by overlapping
loads and no loop; a long one by four vectors an iteration. No load reaches a
page the arguments do not: `tools/check-strings.sh` compiles the file for the
build machine and checks every function against byte-at-a-time answers with
guard pages on both sides, for every variant.

**The monotonic and the wall clock are read directly** (`port/src/okm_clock.c`),
not through the system-call dispatcher.

**A child's use is reported.** `wait4` fills `struct rusage` with the ended
program's processor time and peak memory (`KAL_PINFO_MEMORY`, readable until the
handle is released), and `getrusage(RUSAGE_CHILDREN)` reports the totals of every
child waited for; `getrusage(RUSAGE_SELF)` reports this program's.

**A thread's emulated variable outlives the destructors that read it** (an ok
image, `port/src/image/okm_image.c`). Each variable is a key whose destructor
gave its storage back when the thread ended, and the C++ runtime's key that
runs `thread_local` destructors is created after the variable's, so musl, which
runs key destructors in key order, freed the storage first; under mimalloc,
which writes its free list into a freed block, the destructor read garbage. The
storage is now kept until the last round of destructors.

**An open directory has the identity of its name.** `fstat` of a directory asks
openkal about the directory's own name, `"."` (clause 7.12), and reports its kind,
times and identity; it reported a kind alone, so `st_dev` and `st_ino` were zero
and a program comparing the directory it holds with the one its name refers to
found them different.

**A normal mutex is waited for as the system's library waits for one.** A
contended lock marks the mutex and sleeps until it was free when marked, and an
unlock that finds the mark wakes one waiter; musl spun a hundred times first and
counted its waiters. Four contexts on one mutex took 383 ns a round against the
system's 177, and take 160 (`musl/PATCHES.md`).

**A name is read once on its way to an enquiry.** `stat` and `open` resolve an
absolute name that is already in its plain form without copying it twice and
pass its length on, and the structure is cleared in one store.

**A string of a few hundred bytes takes fewer tests.** `strlen` tests the first
vector alone, the next three together, and then blocks of four from the block
boundary behind the fourth; `strcmp` tests a vector once (the lanes of
`min(a, a == b)` that are zero), aligns the first string to its vector, and
crosses a page a word at a time; `memcmp` tests up to eight vectors together
below 256 bytes.

**A program opens as many files as `getrlimit` states.** The table of open files
holds one for each descriptor (`OKM_MAX_DESC` is `OKM_MAX_FD`, 1024); it held 512,
and the opens past it were refused while `getrlimit(RLIMIT_NOFILE)` stated 1024.

**`<stdatomic.h>` is supplied.** This package is compiled with `-nostdinc` and
publishes the flag, so the compiler's own copy was not on a C program's path; a
C11 program --- and the embedded allocator --- found no such file.

**What a measurement sees.** Where a loader profiles the program
(`openkal.prof`), the library registers its counters: allocations and their
bytes, releases, regions reserved, released, backed, returned and discarded,
waits for a lock or a condition, and waits for the descriptor table
(`port/src/okm_stat.h`). Nothing is registered, and nothing is counted, when
nobody measures.

**Measured against the system's own C library** with `bench/` --- the same
source built with the system's compiler and C library, above this library, and
as an ok image --- and divided by `tools/bench-compare.sh`, which continuous
integration runs on every host and reports. The gates are above this library:
a front end's workloads over openkal-llvm-runtime (L2) and the engine's
warm-prime (L3). Measured on Linux x86_64, hosted and built by GCC, three lines
of 69 exceed 1.15: `clock` (one call through openkal more than the system's
call into the kernel's page, about 2 ns), `memcmp` of 64 bytes misaligned
(0.2 ns) and four contexts opening and closing one file (the descriptor
table's lock).

## As the C library of an ok image (0.22.0)

For the target `<arch>-openkal` (openkal SPEC clause 12) this library is built
into an **ok image**: one artifact per architecture that `okrun` runs on
Linux, macOS and Windows. Nothing of an implementation is beneath it in the
image --- the loader holds the one implementation of the process and binds the
image's `kal_*` imports to it --- so the image form differs from the others in
four places, all in `port/src/image`:

| Item | The image form |
|---|---|
| entry | `int ok_main(void)`, the entry SPEC 12.2 names: the library comes up (if its prioritised constructor has not already brought it up), `main` runs, then the `atexit` handlers and the flush of every stream; the loader runs the finalisers and ends with the status |
| thread-local storage | emulated (SPEC 12.2): `__emutls_get_address` keeps each variable under a key of this library's own |
| `dlopen`, `dlsym`, `dladdr`, `dlclose`, `dlerror` | over libokld (`openkal-ld`), filled from `openkal.exec`; a placed image's `kal_*` imports are bound through a table of every name of `SURFACE.txt`, held weakly so that it requires no interface (SPEC 12.4), then to this image's exports and to images placed with `RTLD_GLOBAL` |
| `dl_iterate_phdr` | this image, then every placed one, so an unwinder finds each image's frames |

The compiler-rt builtins come from `llvm.compiler-rt-builtins` (22.1.8.6), built
with the image's flags, behind the default feature `image-builtins`: on AArch64
a `long double` is 128 bits and `printf` reaches its routines. A package that
supplies the layer itself (`openkal-llvm-runtime`) depends on this one with
`default-features = false`, since a build has one compiler runtime. `examples/image-dlopen` and
`examples/image-early-constructor` are built once on Linux for both
architectures and run through `okrun` on four systems in CI.

### Optional interfaces asked at run time (0.29.6)

An image is built once and run by a loader on the implementation of whatever
machine runs it, a firmware among them. In the image form `openkal.fs`,
`openkal.process` and `openkal.task` are therefore asked at run time
(`OKM_HAS_FS=2`, `OKM_HAS_PROCESS=2`, `OKM_HAS_TASK=2`, `port/src/okm_opt.h`):
each of their names is imported weakly (SPEC 12.4), the call reaches it where it
is bound and the answer of the build without the interface where it is not ---
`ENOSYS`-class errors, one execution context, no files. The image's requirements
then name only what it calls unconditionally. An image of `import std` that uses
neither files nor processes nor threads requires `openkal.abort`, `openkal.env`,
`openkal.memory`, `openkal.stream` and `openkal.time` (with openkal-llvm-runtime
0.20.3; measured: 21 strong imports, 84 weak). Without `openkal.region` the
allocator's memory is backed whole at once, so an arena is 16 MiB rather than
mimalloc's gibibyte (`okm_mimalloc_prim.c`). The libraries built for a known
implementation are unchanged.

### UEFI, and the PE container (0.29.6)

`x86_64-uefi` (a platform's row, PE) is served as Windows is: what the port needs
for the container --- the Microsoft x64 convention's `jmp_buf`, the initialisers'
list, the object-format shims, the compiler-rt requirement --- is selected by
`cfg(object-format = "pe")` (mcpp 2026.11.13.1), the record in
`musl-generated/x86_64-pe` and the private define `OKM_TARGET_PE`. Windows's own
parts (openkal-windows, its entry `okw_start`, the `.exe` retry, its link words)
stay under `cfg(windows)`. On UEFI the implementation is openkal-uefi with
`standalone`, whose `efi_main` hands the program to `__libc_start_main`.

Where the implementation beneath states the interfaces it provides, the optional
ones are taken from it: `cfg(not(interface = "openkal.fs"))` and its two
siblings define `OKM_HAS_FS=0`, `OKM_HAS_PROCESS=0` and `OKM_HAS_TASK=0`
(openkal-uefi provides none of the three). Measured: `import std` with
`std::println` and `std::ranges::sort`, built for `x86_64-uefi` with
openkal-llvm-runtime 0.20.3, is a 1.2 MB EFI application that prints and returns
its status under OVMF in 0.8 s.

Without `openkal.region` the allocator's memory is backed when it is reserved,
and the operating-system layer of mimalloc (port/src/mimalloc) states three
consequences. A reservation is cleared when it is made, because mimalloc reads
reserved memory as zero on its first commit (its page map stores into it
unread; under OVMF, whose pool holds a fill pattern, the first page registered
faulted). An arena is the smallest mimalloc admits, 32 MiB, rather than a
quarter of 1 GiB. The alignment mimalloc states (256 MiB for an arena) is passed
to `kal_alloc` and recorded for `kal_free`, so that an implementation able to
place memory at an alignment (openkal-uefi 0.10.0 places pages) takes no more
than the size; one that is not is asked at the page, and mimalloc aligns within
a larger part. Measured: an ok image carried by a UEFI application (two
allocators, each with one arena) runs under OVMF with 1 GiB or more.

### DOS (0.29.6; technical experiment only)

`i686-dos-musl` (a platform's row, an ELF32 i386 executable behind the stub of
openkal-dos) is served on openkal-dos with `standalone`, whose `okdos_entry`
hands the program to `__libc_start_main`. The row is compiled for
`i386-unknown-none-elf`, where `wint_t` is `int`, so its record is
`musl-generated/i386-none` (shared with the i386 ok image), and the allocator is
musl's own (`malloc-mallocng`): DPMI memory is a machine's few megabytes, which
mimalloc's arenas do not fit. openkal-dos provides `openkal.fs` and neither
`openkal.process` nor `openkal.task`, so files are the C library's
(`OKM_HAS_FS=1`) and processes and threads are absent, as on UEFI. Measured under
DOSBox Staging with CWSDPMI: a C++23 program with `import std`,
`std::ranges::sort`, `std::println`, an exception crossing a frame,
`std::this_thread::sleep_for` and `getenv` prints and returns its status, and one
with `std::filesystem` and `std::fstream` writes, appends, reads, renames, lists,
resizes and removes files and directories.

## What runs above it

| | |
| --- | --- |
| `examples/posix` | 32 observations, each written so that it can fail |
| `examples/net` | 35 over sockets, datagrams and readiness, on the loopback address |
| `examples/subprocess` | 22 observations: another program started five ways, where its output went in each of them, how an abnormal end is reported, and three refusals checked as refusals |
| `examples/identifiers` | three names a program above this library may use, asserted by compiling |
| `examples/process-identity` | 13 observations: `getpid` is the environment's identifier, another program finds a running one by it (`kill(pid, 0)`, `getsid`) and an ended one gone, and the scheduling policies and nice values reach a context's claim on the processors (0.24.0) |
| `examples/locks` | 13 observations: `flock` and `F_OFD_SETLK` exclude another open of the same file and are released by closing it (0.24.0) |
| `examples/malloc-threads` | 3 observations: every block four threads make, pass between them and free keeps its bytes over three generations of threads, `realloc` keeps them across classes, and the cost of an allocation at one, two and four threads (0.25.0) |
| `examples/strings` | 6 observations: `memcmp` and `strlen` agree with the byte-at-a-time answer at every alignment and length, and a string ending before an unmapped page is read without a fault (0.25.0) |
| `examples/wordcount` | the same three counts as the system's own `wc` |
| [`mcpplibs/sbase`](https://github.com/mcpplibs/sbase) | all 97 suckless base utilities, sources unmodified, 50 comparisons against the system's own tools |

The third is the one the specification's claim is actually tested by. sbase has
no Windows support and does not build on macOS as it stands — three of its tools
include `<sys/sysmacros.h>`, which is a header of the Linux C libraries, and four
use `st_mtim` where that system's C library has `st_mtimespec`. Neither obstacle
is in a kernel; both are the C library, and this package removes them by being
present rather than by being adapted to.

## Relation to `openkal-libc`

This package was `openkal-libc` up to version 0.2.0, and the version line
continues rather than restarting: 0.1.0 and 0.2.0 name the earlier package in
this repository's own tags, so a version that restarted at 0.1.0 would give one
tag two meanings. The name changed at 0.3.0 and the numbers do not go backwards.
 That package was a probe of
243 lines exporting 14 names — it did the two things the specification places
outside itself, and it was not a C library. It has no separate existence now:
its path resolution is the resolver described above, and its mutex is musl's.

## Continuous integration

| system | toolchain |
| --- | --- |
| Linux | gcc, llvm |
| macOS | llvm |
| Windows | gcc, producing PE |

The third toolchain mcpp offers is absent, and the reason is a property of the
sources rather than a gap: musl's four remaining assembly definitions are in an
object format that toolchain does not assemble, so the question it would answer
is not one this package can ask.

## License

The port is Apache-2.0. The vendored musl sources under `musl/` are MIT, and
`musl/COPYRIGHT` is unchanged.

## OpenKal 0.26 dependency group

Version 0.30.1 names UEFI 0.13 and DOS 0.3, which provide `openkal.process`: a
started program runs to its end before the start returns (OpenKal clause 7.19),
through `LoadImage` and `StartImage` on the firmware and EXEC on DOS. The port
takes the interface from the implementation's statement, so `posix_spawn` and
`waitpid` start and wait for a program on both rows with the same sources; the
C library is unchanged.

Version 0.30.0 selects OpenKal 0.26 and its implementations: Linux 0.27, macOS
0.24, Windows 0.23, FreeBSD 0.2, UEFI 0.12, DOS 0.2 and OpenSBI 0.10, and places
further images with openkal-ld ^0.7 (openkal-image 0.7.0). OpenKal 0.26 bounds a
start by the environment alone and states what an observation of a unit answers;
the C library is unchanged.

## OpenKal 0.25 dependency group

Version 0.29.6 asks for `openkal.fs`, `openkal.process` and `openkal.task` at run
time in an ok image, sizes the allocator's arenas for memory that is backed at
once, takes the optional interfaces from the implementation's statement, and
serves UEFI by the PE container (above); it requires mcpp 2026.11.13.1.

Version 0.29.5 names openkal-linux ^0.26.3, whose processor time on i386 is read
through the sixty-four bit clock, and adds i386 (above).

Version 0.29.4 names openkal-windows ^0.21.1. 0.29.3 named ^0.22.1, the first
release with the handle correction, and so left the line the rest of the family
is on: openkal-run names openkal-windows ^0.21.0 and mcpplibs.os bounds it below
0.22, and a build that held either beside this C library on Windows was refused.
The correction is released on the 0.21 line as 0.21.1, and this version names
it. Nothing else differs from 0.29.3.

Version 0.29.3 delivers what a readiness enquiry held together with what else has
arrived, for every call that delivers it. `poll` and `select` answer for a
connection by taking one byte and holding it. `read` returned that byte with the
rest of what had arrived; `recv`, `recvfrom` and `recvmsg` returned the byte alone,
so a program that polls before each `recv` took a stream one byte per wakeup:
1000 calls for 1000 bytes sent in one, where `read` and a kernel's socket take one
(#52). The delivery is one function, `okm_take_ahead`, which both paths call.
`examples/net` sends a thousand bytes and counts the calls through `poll` and
`recv`, and through `poll` and `recvmsg` with two buffers. This version also names
openkal-linux ^0.26.1, openkal-macos ^0.23.1 and openkal-windows ^0.22.1, which
retire a handle before closing it (openkal-linux#53): above this C library a file
opened while another thread closed a socket had its reads and writes reach
descriptor 0.

Version 0.29.2 places further images with openkal-ld ^0.6 (openkal-image 0.6.0,
whose members share one version); the loader itself is unchanged.

Version 0.29.1 names openkal-freebsd ^0.1, standalone, on FreeBSD, as Linux's
and macOS's implementations are named, and links a program above it statically,
as on Linux. The rows `x86_64-freebsd-musl` and `aarch64-freebsd-musl` are this
C library over that implementation.

Version 0.29.0 selects OpenKal 0.25, Linux 0.26, macOS 0.23, Windows 0.21 and
OpenSBI 0.9.

**A program is looked for by the system's conventions.** `execvp`, `execvpe`,
`execlp` and `posix_spawnp` search the PATH through one function, which takes
the list separator and the program suffixes from the system the implementation
names (`kal_env_system`, openkal clause 11 entry 30). Where it is `windows`, PATH
is split on a semicolon, a name holding a backslash or a volume is not searched
for, and in each entry a name that carries a suffix is tried as given and a name
without one with each suffix `PATHEXT` lists, in its order (`.COM;.EXE;.BAT;.CMD`
where it is not set), as Windows' command interpreter searches. Every
other system keeps POSIX's colon and no suffix. Until 0.29.0 the entries were
split on a colon everywhere, and musl's own `execvp` is now replaced too, so the
two ways of searching agree.

**`link` and `linkat` give a file a second name** (`kal_fs_hard_link`, openkal
0.25), with no flags: a final link of the first name receives the second name
itself, and `AT_SYMLINK_FOLLOW` or any other flag is `EINVAL`. A directory is
`EPERM`, two volumes are `EXDEV`, a volume that keeps one name per file
(`KAL_FS_PROP_HARD_LINKS` not claimed) is `ENOTSUP`, and a name that is taken is
`EEXIST`. They reported `ENOSYS` before.

**The arrangement is stated:** `requires = ["mcpp:kernel-abi=openkal"]`. An
engine that checks that the requirements of the layers form no circle (mcpp
2026.11.10.1, `layer-cycle`) refuses a kernel-abi written above a C library
placed beneath this one; the hosted and standalone arrangements name an
implementation and resolve as before.

## OpenKal 0.24 dependency group

Version 0.28.1 keeps a directory's absolute name whole at any length. A name
of 512 bytes or more was kept truncated, and a relative name opened through
the directory's descriptor was resolved against the truncated prefix
(mcpplibs/openkal-musl#83). A name that cannot be kept now leaves the
directory's name unknown: names beneath it are resolved through its handle,
an ascending name is refused, and `fchdir` to it reports `ENOMEM`. The
`long-names` probe covers names across the boundary, relative creation,
`fstatat`, `renameat`, ascent, `fchdir`, a decoy named by the truncated prefix,
and removal through descriptors. The dependencies are compatible ranges.

Version 0.28.0 selects OpenKal 0.24, Linux 0.25, macOS 0.22, Windows 0.20
and image bindings 0.5. The C library retains its existing POSIX surface and
allocator choices. Declared process units are supplied by the kernel-ABI
implementation or image runner beneath it.
