/* A program given fewer directories than the whole file system gives them on
 * (openkal-musl 0.27.0, port/src/okm_spawn.c; openkal 0.23).
 *
 * This program starts itself through openkal with two directories granted,
 * both read-only: a directory of its own, as the one it runs in, and the
 * directory its file is in. That program starts itself again through
 * `posix_spawn', which names no directories; the third program tries to create
 * a file in the directory it runs in. Given on, the directories are read-only
 * for it too, and the creation is refused; given the implementation's
 * defaults, it would be written. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <openkal.h>
#include <okm_preopen.h>
#include "../../../tests/mtest_protocol.h"

extern char** environ;

static int failures;
static void check(int held, const char* what)
{
	mtp_observe(what, held);
	printf("%s: %s\n", held ? "ok" : "FAIL", what);
	if (!held) failures++;
}

static char g_self[4096];

/* The third program: the directory it runs in, written. */
static int grandchild(void)
{
	char where[4096];
	if (!getcwd(where, sizeof where)) return 70;
	const int fd = open("created-by-the-third.txt", O_CREAT | O_WRONLY, 0600);
	if (fd >= 0) { close(fd); unlink("created-by-the-third.txt"); return 61; }
	return 60;
}

/* A program that records what it reaches of the root (okm_preopen.h): an
 * absent name asked about, and a present file read. */
static int recording(const char* dir)
{
	char record[4096], name[4096];
	snprintf(record, sizeof record, "%s/record", dir);
	if (okm_preopen_attenuate("/", KAL_DIR_RECORDED, record) != 0) return 80;
	snprintf(name, sizeof name, "%s/absent.h", dir);
	if (access(name, F_OK) == 0) return 81;
	snprintf(name, sizeof name, "%s/present.txt", dir);
	const int fd = open(name, O_RDONLY);
	if (fd < 0) return 82;
	close(fd);
	return 0;
}

/* Whether the record holds the entry `kind' and `dir/leaf', the name relative
 * to the root. */
static int recorded(const char* dir, char kind, const char* leaf)
{
	char record[4096], want[4096], buf[65536];
	snprintf(record, sizeof record, "%s/record", dir);
	const int n = snprintf(want, sizeof want, "%c%s/%s", kind, dir + 1, leaf) + 1;
	const int fd = open(record, O_RDONLY);
	if (fd < 0) return 0;
	const ssize_t got = read(fd, buf, sizeof buf);
	close(fd);
	for (ssize_t at = 0; at < got; at += (ssize_t)strlen(buf + at) + 1)
		if ((ssize_t)n - 1 == (ssize_t)strlen(buf + at) && !memcmp(buf + at, want, n)) return 1;
	return 0;
}

/* A PROGRAM OF ANOTHER ENVIRONMENT (0.30.4, openkal-musl#93): `path' started
 * with `argv' and exactly `envp', its standard output read whole. `closefrom'
 * is the descriptor `posix_spawn_file_actions_addclosefrom_np' is given, or -1
 * for none. Returns posix_spawn's answer. */
static int external(const char* path, char* const argv[], char* const envp[], int closefrom,
                    char* out, size_t cap)
{
	int p[2];
	if (pipe(p) != 0) return errno;
	posix_spawn_file_actions_t fa;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, p[1], 1);
	int e = closefrom >= 0 ? posix_spawn_file_actions_addclosefrom_np(&fa, closefrom) : 0;
	pid_t pid = 0;
	if (!e) e = posix_spawn(&pid, path, &fa, 0, argv, envp);
	posix_spawn_file_actions_destroy(&fa);
	close(p[1]);
	size_t used = 0;
	if (!e) {
		ssize_t got;
		while (used + 1 < cap && (got = read(p[0], out + used, cap - 1 - used)) > 0) used += (size_t)got;
		int status = 0;
		waitpid(pid, &status, 0);
	}
	out[used] = 0;
	close(p[0]);
	return e;
}

/* The descriptors past the three that `ls -l /proc/self/fd' lists, less the
 * one ls opened to list them. */
static int descriptors_past_three(const char* listing)
{
	int n = 0;
	for (const char* line = listing; line && *line;) {
		const char* end = strchr(line, '\n');
		const char* arrow = strstr(line, " -> ");
		if (arrow && (!end || arrow < end)) {
			const char* number = arrow;
			while (number > line && number[-1] != ' ') number--;
			if (atoi(number) >= 3 && strncmp(arrow + 4, "/proc/", 6) != 0) n++;
		}
		line = end ? end + 1 : 0;
	}
	return n;
}

/* The second program: the third, through posix_spawn. */
static int child(void)
{
	char* argv[] = { g_self, "--third", 0 };
	pid_t pid;
	const int e = posix_spawn(&pid, g_self, 0, 0, argv, environ);
	if (e) return 50;
	int status = 0;
	if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status)) return 51;
	return WEXITSTATUS(status);
}

static struct kal_dir root(void)
{
	for (kal_uintptr i = 0; i < kal_fs_preopen_count(); ++i) {
		struct kal_dir d = { 0 }; char n[8]; kal_uintptr l = 0;
		if (kal_fs_preopen(i, &d, n, sizeof n, &l) == kal_ok && l == 1 && n[0] == '/') return d;
	}
	struct kal_dir none = { 0 };
	return none;
}

static int read_only(struct kal_dir from, const char* path, struct kal_dir* out)
{
	struct kal_dir d = { 0 };
	int e = kal_fs_open_dir(from, path + 1, strlen(path + 1), &d);
	if (e != kal_ok) { printf("   %s is not opened: %d\n", path, e); return 0; }
	struct kal_dir_rights r = { 0 };
	r.self_size = sizeof r;
	r.flags = KAL_DIR_READ_ONLY;
	e = kal_fs_dir_attenuate(d, &r, out);
	if (e != kal_ok) printf("   %s is not attenuated: %d\n", path, e);
	return e == kal_ok;
}

int main(int argc, char** argv)
{
	/* The mtest protocol where a runner asked for it (tests/mtest_protocol.h). */
	if (mtp_begin("grants")) return 0;
	const kal_intptr n = kal_env_image(g_self, sizeof g_self - 1);
	if (n <= 0) { printf("FAIL: the program's own file is named\n"); return 1; }
	g_self[n] = 0;
	/* The program's name as it was started may be relative to the directory
	 * it was started in; the starts below name it from the root. */
	char named[4096];
	if (realpath(g_self, named)) strcpy(g_self, named);
	if (argc > 1 && !strcmp(argv[1], "--second")) return child();
	if (argc > 1 && !strcmp(argv[1], "--third")) return grandchild();
	if (argc > 2 && !strcmp(argv[1], "--recording")) return recording(argv[2]);

	printf("-- openkal-musl grants probe --\n");
	if (!(kal_props(KAL_IFACE_PROCESS) & KAL_PROCESS_PROP_GRANT_DIR)
	    || !(kal_fs_props(root()) & KAL_FS_PROP_ATTENUATE)) {
		printf("this system grants no directories, or does not attenuate them\n-- failures: 0 --\n");
		return 0;
	}
	char made[] = "/tmp/okm-grants-XXXXXX";
	check(mkdtemp(made) != 0, "a directory of the program's own");
	/* By the names the environment resolves them to: a grant is opened
	 * beneath the root, and on macOS /tmp is a symbolic link elsewhere
	 * (/private/tmp), which a name opened beneath a directory does not leave
	 * it to follow. */
	char dir[4096], bin[4096];
	check(realpath(made, dir) != 0, "the directory's name, resolved");
	strcpy(bin, g_self);
	*strrchr(bin, '/') = 0;
	struct kal_dir mine = { 0 }, its = { 0 };
	check(read_only(root(), dir, &mine) && read_only(root(), bin, &its), "both directories, read-only");
	const struct kal_preopen grants[2] = { { mine, dir, strlen(dir) }, { its, bin, strlen(bin) } };
	const char* args[] = { g_self, "--second" };
	const kal_uintptr lens[] = { strlen(g_self), 8 };
	const struct kal_spawn how = { root(), mine, 0, grants, 2, 0 };
	struct kal_process p = { 0 };
	int status = -1, terminated = 0;
	const int started = kal_process_spawn(&how, g_self + 1, strlen(g_self + 1), args, lens, 2, 0, 0, 0, 0, &p);
	check(started == kal_ok, "the second program starts with the two");
	if (started != kal_ok) printf("   %s is not started: %d\n", g_self, started);
	if (started == kal_ok) { kal_process_wait(p, &status, &terminated); kal_close((struct kal_handle){KAL_KIND_PROCESS, (p).h}); }
	printf("   the third program reported %d\n", status);
	check(!terminated && status != 61, "a program it starts holds them read-only too: it creates nothing there");
	check(!terminated && status == 60, "and is refused the creation");

	/* A HELD DIRECTORY RECORDED AT THE PROGRAM'S OWN REQUEST: a program started
	 * through posix_spawn records the root, asks about an absent name and reads
	 * a file; the record names both, relative to the root, and ends with the
	 * program's end. */
	{
		char present[4096];
		snprintf(present, sizeof present, "%s/present.txt", dir);
		const int fd = open(present, O_CREAT | O_WRONLY, 0600);
		if (fd >= 0) close(fd);
		char* rargv[] = { g_self, "--recording", dir, 0 };
		pid_t pid;
		int status = -1;
		const int e = posix_spawn(&pid, g_self, 0, 0, rargv, environ);
		if (!e) waitpid(pid, &status, 0);
		check(!e && WIFEXITED(status) && WEXITSTATUS(status) == 0, "a program records the root it holds");
		if (e || !WIFEXITED(status) || WEXITSTATUS(status)) printf("   it reported %d\n", WIFEXITED(status) ? WEXITSTATUS(status) : -1);
		check(recorded(dir, 'a', "absent.h"), "the record names the absent name it asked about");
		check(recorded(dir, 'r', "present.txt"), "and the file it read");
		char record[4096];
		snprintf(record, sizeof record, "%s/record", dir);
		unlink(record); unlink(present);
	}
	/* A PROGRAM OF ANOTHER ENVIRONMENT, STARTED WITH NOTHING BEYOND THE THREE
	 * STREAMS (0.30.4, openkal-musl#93). Started as usual it receives the
	 * directories this program holds as descriptors it does not read; started
	 * after `posix_spawn_file_actions_addclosefrom_np(&fa, 3)' it holds only
	 * the three, and its environment is exactly the one it was given. */
	if (access("/proc/self/fd", F_OK) == 0 && access("/bin/ls", X_OK) == 0 && access("/usr/bin/env", X_OK) == 0) {
		static char listing[65536];
		char* ls_argv[] = { "ls", "-l", "/proc/self/fd", 0 };
		char* given[] = { "OKM_GIVEN=1", "OKM_SECOND=two words", 0 };
		const int plain = external("/bin/ls", ls_argv, given, -1, listing, sizeof listing);
		check(plain == 0 && descriptors_past_three(listing) > 0,
		      "a program of another environment started as usual receives the directories as descriptors");
		const int bare = external("/bin/ls", ls_argv, given, 3, listing, sizeof listing);
		check(bare == 0 && descriptors_past_three(listing) == 0,
		      "started after addclosefrom_np(3) it holds nothing beyond the three streams");
		if (bare != 0 || descriptors_past_three(listing) != 0) printf("%s", listing);
		char* env_argv[] = { "env", 0 };
		const int e = external("/usr/bin/env", env_argv, given, 3, listing, sizeof listing);
		check(e == 0 && !strcmp(listing, "OKM_GIVEN=1\nOKM_SECOND=two words\n"),
		      "and its environment is exactly the one it was given");
		if (e != 0 || strcmp(listing, "OKM_GIVEN=1\nOKM_SECOND=two words\n")) printf("%s", listing);
		posix_spawn_file_actions_t fa;
		posix_spawn_file_actions_init(&fa);
		posix_spawn_file_actions_addclosefrom_np(&fa, 4);
		pid_t pid = 0;
		check(posix_spawn(&pid, "/usr/bin/env", &fa, 0, env_argv, given) == ENOSYS,
		      "keeping some grants and not others (addclosefrom_np(4)) is refused");
		posix_spawn_file_actions_destroy(&fa);
		posix_spawn_file_actions_init(&fa);
		posix_spawn_file_actions_addclosefrom_np(&fa, 1);
		check(posix_spawn(&pid, "/usr/bin/env", &fa, 0, env_argv, given) == ENOSYS,
		      "and so is closing a standard stream (addclosefrom_np(1))");
		posix_spawn_file_actions_destroy(&fa);
	} else {
		printf("   this system has no /proc/self/fd: the program of another environment is not observed\n");
	}
	rmdir(made);
	printf("-- failures: %d --\n", failures);
	return failures != 0;
}
