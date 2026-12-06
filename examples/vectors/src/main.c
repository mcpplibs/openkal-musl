/* A program is given every argument and every variable it was started with
 * (openkal-musl 0.30.5; openkal 0.26, clause 7.6: a start is bounded by the
 * system alone).
 *
 * The library kept the two vectors in arrays of 256 and 512 entries
 * (port/src/okm_start.c): a program started with more was given the first 255
 * arguments in `main' and the first 511 variables in `environ', and nothing
 * said so. Measured through mcpplibs.os's tests over openkal-platform 0.31.0 to
 * 0.32.1: started with 2004 arguments, `main' was given 255.
 *
 *   vectors            starts itself through posix_spawn with a thousand
 *                      arguments and a thousand variables, and checks what the
 *                      copy counted
 *   vectors count ...  what `main' and `environ' hold: the arguments after
 *                      `count' that are a0, a1, ... in order, the variables
 *                      OKM_VECTOR_nnnn listed in `environ', and those getenv
 *                      finds with their values (CI starts an ok image this way
 *                      through the runner) */
#define _GNU_SOURCE
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include <openkal.h>
#include "../../../tests/mtest_protocol.h"

enum { N = 1000 };

extern char** environ;

static int failures;
static void check(int held, const char* what)
{
	mtp_observe(what, held);
	printf("%s: %s\n", held ? "ok" : "FAIL", what);
	if (!held) failures++;
}

static int count(int argc, char** argv)
{
	int args = 0;
	for (int i = 2; i < argc; i++) {
		char want[16];
		snprintf(want, sizeof want, "a%d", i - 2);
		if (!strcmp(argv[i], want)) args++;
	}
	int listed = 0;
	for (char** e = environ; *e; e++)
		if (!strncmp(*e, "OKM_VECTOR_", 11)) listed++;
	int found = 0;
	for (int i = 0; i < N; i++) {
		char name[32], want[16];
		snprintf(name, sizeof name, "OKM_VECTOR_%04d", i);
		snprintf(want, sizeof want, "v%d", i);
		const char* v = getenv(name);
		if (v && !strcmp(v, want)) found++;
	}
	printf("%d %d %d %d\n", argc - 2, args, listed, found);
	return 0;
}

static char  g_self[4096];
static char* g_args[N + 3];
static char  g_arg_text[N][16];
static char* g_vars[N + 1];
static char  g_var_text[N][32];

int main(int argc, char** argv)
{
	if (argc > 1 && !strcmp(argv[1], "count")) return count(argc, argv);
	/* The mtest protocol where a runner asked for it (tests/mtest_protocol.h). */
	if (mtp_begin("vectors")) return 0;
	printf("-- openkal-musl vectors probe --\n");
	const kal_intptr n = kal_env_image(g_self, sizeof g_self - 1);
	if (n <= 0) { printf("FAIL: the program's own file is named\n"); return 1; }
	g_self[n] = 0;
	char named[4096];
	if (realpath(g_self, named)) strcpy(g_self, named);

	g_args[0] = g_self;
	g_args[1] = "count";
	for (int i = 0; i < N; i++) {
		snprintf(g_arg_text[i], sizeof g_arg_text[i], "a%d", i);
		g_args[2 + i] = g_arg_text[i];
	}
	g_args[N + 2] = 0;
	for (int i = 0; i < N; i++) {
		snprintf(g_var_text[i], sizeof g_var_text[i], "OKM_VECTOR_%04d=v%d", i, i);
		g_vars[i] = g_var_text[i];
	}
	g_vars[N] = 0;

	int p[2];
	check(pipe(p) == 0, "a pipe for the copy's report");
	posix_spawn_file_actions_t fa;
	posix_spawn_file_actions_init(&fa);
	posix_spawn_file_actions_adddup2(&fa, p[1], 1);
	pid_t pid = 0;
	const int e = posix_spawn(&pid, g_self, &fa, 0, g_args, g_vars);
	posix_spawn_file_actions_destroy(&fa);
	close(p[1]);
	char out[256];
	size_t used = 0;
	ssize_t got;
	while (!e && used + 1 < sizeof out && (got = read(p[0], out + used, sizeof out - 1 - used)) > 0) used += (size_t)got;
	out[used] = 0;
	close(p[0]);
	int status = -1;
	if (!e) waitpid(pid, &status, 0);
	check(!e && WIFEXITED(status) && WEXITSTATUS(status) == 0,
	      "a copy starts with a thousand arguments and a thousand variables");
	printf("   the copy counted: %s", used ? out : "nothing\n");
	char want[64];
	snprintf(want, sizeof want, "%d %d %d %d\n", N, N, N, N);
	check(!strcmp(out, want), "main is given every argument, environ every variable, and getenv finds each");
	printf("-- failures: %d --\n", failures);
	return failures != 0;
}
