#include <stdlib.h>

void _exit(int code);

__attribute__((weak,noreturn))
void _exit(int code __attribute__((unused)))
{
	while (1)
	{
		;
	}
}

// ----------------------------------------------------------------------------

__attribute__((weak,noreturn))
void abort(void)
{
	exit(1);
}

// ----------------------------------------------------------------------------
