// The search for Luma3DS's option, on its own template and on files that must be left alone. ini_test <config.ini>
#include "../common/luma_ini.h"
#include <stdio.h>
static int bad;
static void expect(const char *t, char want) { long p = luma_ini_find(t, strlen(t)); char got = p < 0 ? '-' : t[p]; if (got != want) { printf("wrong (%c, not %c): %s\n", got, want, t); bad = 1; } }
int main(int c, char **v)
{
	expect("[boot]\nenable_external_firm_and_modules = 0\n", '0');
	expect("[boot]\r\n  enable_external_firm_and_modules=1 \r\nx = 0", '1');
	expect("[boot]\nenable_external_firm_and_modules = 0", '0');
	expect("; enable_external_firm_and_modules = 0\n[boot]\n; enable_external_firm_and_modules = 0\n", '-');
	expect("[misc]\nenable_external_firm_and_modules = 0\n", '-');
	expect("[boot]\nenable_external_firm_and_modules = 0\nenable_external_firm_and_modules = 0\n", '-');
	expect("[boot]\nenable_external_firm_and_modules = 01\n", '-');
	expect("[boot]\nenable_external_firm_and_modules =\n", '-');
	expect("[boot]\nenable_external_firm_and_modules2 = 0\n", '-');
	expect("", '-');
	if (c > 1) {
		static char t[0x2400]; FILE *f = fopen(v[1], "rb"); size_t n = f ? fread(t, 1, sizeof t, f) : 0; long p = luma_ini_find(t, n);
		if (p < 40) { puts("not found in the real file"); bad = 1; } else printf("real file, %zu bytes: \"%.36s\"\n", n, t + p - 35);
	}
	puts(bad ? "FAILED" : "ok");
	return bad;
}
