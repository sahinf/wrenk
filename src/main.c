#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "power.h"
#include "color.h"
#include "run.h"

static void
usage(void)
{
	printf("usage: wrenk <cmd> [args...]\n");
}

int
main(int argc, char **argv)
{
	if (argc < 2) {
		usage();
		return 1;
	}
	if (strcmp(argv[1], "power") == 0)
		return cmd_power(argc - 1, argv + 1);
	if (strcmp(argv[1], "brightness") == 0)
		return cmd_brightness(argc - 1, argv + 1);
	if (strcmp(argv[1], "power-info") == 0)
		return cmd_power_info(argc - 1, argv + 1);
	if (strcmp(argv[1], "info") == 0)
		return cmd_info(argc - 1, argv + 1);
	if (strcmp(argv[1], "icc") == 0)
		return cmd_icc(argc - 1, argv + 1);
	if (strcmp(argv[1], "features") == 0)
		return cmd_features(argc - 1, argv + 1);
	if (strcmp(argv[1], "run") == 0)
		return cmd_run(argc - 1, argv + 1);
	if (strcmp(argv[1], "test") == 0)
		return cmd_test(argc - 1, argv + 1);
	usage();
	return 1;
}
