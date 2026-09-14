#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <string.h>
#include "power.h"

int
cmd_power(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	fprintf(stderr, "Error: power: not implemented yet\n");
	return 1;
}

int
cmd_brightness(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	fprintf(stderr, "Error: brightness: not implemented yet\n");
	return 1;
}

int
cmd_power_info(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	fprintf(stderr, "Error: power-info: not implemented yet\n");
	return 1;
}
