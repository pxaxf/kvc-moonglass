#include "dcim.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#ifndef DCIM
#define DCIM "sdmc:/DCIM"
#endif
#define PER_FOLDER 100

bool dcim_next(char *out, size_t cap, const char *ext)
{
	char path[64];
	int folder = 0, files = 0, highest = 0;
	mkdir(DCIM, 0777);
	DIR *d = opendir(DCIM);
	if (!d) return false;
	bool have[1000] = {0};
	for (struct dirent *e; (e = readdir(d)); )
		if (strlen(e->d_name) == 8 && !strcasecmp(e->d_name + 3, "NIN03") && atoi(e->d_name) >= 100) {
			int n = atoi(e->d_name);
			if (n <= 999) { have[n] = true; if (n > folder) folder = n; }
		}
	closedir(d);

	// numbers run on across folders, for photos and videos together
	for (int f = 100; f <= folder; f++) {
		if (!have[f]) continue;
		snprintf(path, sizeof path, DCIM "/%dNIN03", f);
		if (!(d = opendir(path))) continue;
		files = 0;
		for (struct dirent *e; (e = readdir(d)); ) {
			const char *s = e->d_name;
			if (strlen(s) != 12 || s[3] != '_' || s[8] != '.') continue;
			files++;
			if (isdigit((unsigned char)s[4]) && isdigit((unsigned char)s[7]) && atoi(s + 4) > highest) highest = atoi(s + 4);
		}
		closedir(d);
	}
	if (highest >= 9999) return false;
	if (!folder) folder = 100;
	else if (files >= PER_FOLDER && folder < 999) folder++;
	snprintf(path, sizeof path, DCIM "/%dNIN03", folder);
	mkdir(path, 0777);
	snprintf(out, cap, "%s/HNI_%04d.%s", path, highest + 1, ext);
	return true;
}
