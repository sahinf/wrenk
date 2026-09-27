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
	printf("usage: wrenk <cmd> [args...]\n"
		"\n"
		"  power on|off|toggle [PATTERN]   set output power\n"
		"  brightness PATTERN VALUE        set brightness in percent\n"
		"  power-info [PATTERN]            show power and brightness state\n"
		"  features                        list what the compositor supports\n"
		"  info [OUTPUT|*]                 show output color descriptions\n"
		"  icc OUTPUT                      write the output profile to stdout\n"
		"  run [DESC] -- CMD               launch CMD with tagged surfaces\n"
		"  test                            run the conformance battery\n"
		"  help                            show this help\n"
		"  --except PAT excludes matches for power, brightness, power-info\n");
}

int
main(int argc, char **argv)
{
	if (argc < 2) {
		usage();
		return 1;
	}
	if (strcmp(argv[1], "help") == 0 ||
	    strcmp(argv[1], "-h") == 0 ||
	    strcmp(argv[1], "--help") == 0) {
		usage();
		return 0;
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
