// Finds the one digit in Luma3DS's config.ini that belongs to
// "enable_external_firm_and_modules". Nothing else in the file is ever touched.
#pragma once
#include <stddef.h>
#include <string.h>

// Position of the '0' or '1', or -1 if the line is not there exactly once in [boot].
static inline long luma_ini_find(const char *t, size_t n)
{
	static const char key[] = "enable_external_firm_and_modules";
	long found = -1;
	int boot = 0;
	for (size_t i = 0; i < n; ) {
		size_t e = i, p;
		while (e < n && t[e] != '\n') e++;
		for (p = i; p < e && (t[p] == ' ' || t[p] == '\t'); p++) {}
		if (p < e && t[p] == '[') boot = e - p >= 6 && !memcmp(t + p, "[boot]", 6);
		else if (boot && e - p > sizeof key - 1 && !memcmp(t + p, key, sizeof key - 1)) {
			p += sizeof key - 1;
			while (p < e && (t[p] == ' ' || t[p] == '\t')) p++;
			if (p >= e || t[p++] != '=') return -1;
			while (p < e && (t[p] == ' ' || t[p] == '\t')) p++;
			if (p >= e || (t[p] != '0' && t[p] != '1') || found >= 0) return -1;
			found = (long)p;
			for (p++; p < e; p++) if (t[p] != ' ' && t[p] != '\t' && t[p] != '\r') return -1;
		}
		i = e + 1;
	}
	return found;
}
