#define _GNU_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <getopt.h>
#include <unistd.h>
#include <linux/limits.h>
#include "run.h"

static void
usage(void)
{
	printf("usage: run [DESC] -- CMD\n"
		"DESC:\n"
		"  --primaries srgb|bt2020|display_p3|adobe_rgb|custom:rx,ry,gx,gy,bx,by,wx,wy\n"
		"  --tf gamma22|srgb|pq|hlg|...\n"
		"  --luminances min,max,ref\n"
		"  --max-cll N\n"
		"  --max-fall N\n"
		"  --icc /path\n");
}

static char *
shim_path(void)
{
	const char *override = getenv("WRENKSHIM");
	if (override)
		return strdup(override);

	char exe[PATH_MAX];
	ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
	if (n < 0)
		return NULL;
	exe[n] = '\0';

	char *slash = strrchr(exe, '/');
	if (!slash)
		return NULL;
	*slash = '\0';

	char *path;
	if (asprintf(&path, "%s/libwrenkshim.so", exe) < 0)
		return NULL;
	return path;
}

int
cmd_run(int argc, char **argv)
{
	static const struct option opts[] = {
		{"primaries", required_argument, 0, 'p'},
		{"tf", required_argument, 0, 't'},
		{"luminances", required_argument, 0, 'l'},
		{"max-cll", required_argument, 0, 'c'},
		{"max-fall", required_argument, 0, 'f'},
		{"icc", required_argument, 0, 'i'},
		{"help", no_argument, 0, 'h'},
		{0},
	};
	const char *primaries = NULL;
	const char *tf = NULL;
	const char *luminances = NULL;
	const char *max_cll = NULL;
	const char *max_fall = NULL;
	const char *icc = NULL;
	int c;

	while ((c = getopt_long(argc, argv, "+p:t:l:c:f:i:h", opts, NULL)) != -1) {
		switch (c) {
		case 'p':
			primaries = optarg;
			break;
		case 't':
			tf = optarg;
			break;
		case 'l':
			luminances = optarg;
			break;
		case 'c':
			max_cll = optarg;
			break;
		case 'f':
			max_fall = optarg;
			break;
		case 'i':
			icc = optarg;
			break;
		case 'h':
			usage();
			return 0;
		default:
			usage();
			return 1;
		}
	}

	if (optind >= argc) {
		fprintf(stderr, "Error: run: missing command\n");
		usage();
		return 1;
	}

	unsetenv("WRENK_PRIMARIES");
	unsetenv("WRENK_TF");
	unsetenv("WRENK_LUMINANCES");
	unsetenv("WRENK_MAX_CLL");
	unsetenv("WRENK_MAX_FALL");
	unsetenv("WRENK_ICC");
	if (primaries)
		setenv("WRENK_PRIMARIES", primaries, 1);
	if (tf)
		setenv("WRENK_TF", tf, 1);
	if (luminances)
		setenv("WRENK_LUMINANCES", luminances, 1);
	if (max_cll)
		setenv("WRENK_MAX_CLL", max_cll, 1);
	if (max_fall)
		setenv("WRENK_MAX_FALL", max_fall, 1);
	if (icc)
		setenv("WRENK_ICC", icc, 1);

	char *shim = shim_path();
	if (!shim) {
		fprintf(stderr, "Error: run: could not find shim library\n");
		return 1;
	}

	const char *old = getenv("LD_PRELOAD");
	char *preload;
	if (old) {
		if (asprintf(&preload, "%s:%s", shim, old) < 0)
			preload = NULL;
	} else {
		preload = shim;
		shim = NULL;
	}
	free(shim);
	if (!preload) {
		fprintf(stderr, "Error: run: out of memory\n");
		return 1;
	}

	setenv("LD_PRELOAD", preload, 1);
	free(preload);

	execvp(argv[optind], argv + optind);
	fprintf(stderr, "Error: run: failed to execute '%s': ", argv[optind]);
	perror(NULL);
	return 1;
}
