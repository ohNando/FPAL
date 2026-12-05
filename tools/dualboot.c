// SPDX-License-Identifier: Apache-2.0
#include "dualboot.h"

#include <dirent.h>
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Boot entries live under the EFI global variable GUID. */
#define EFI_GLOBAL_GUID "8be4df61-93ca-11d2-aa0d-00e098032b8c"
#define WINDOWS_ENTRY "Windows Boot Manager"

/* "Boot" + four upper-case hex digits + "-" + the global GUID. */
static bool is_boot_entry(const char *name) {
	if (strncmp(name, "Boot", 4) != 0 || strlen(name) != 8 + 1 + 36)
		return false;
	for (int i = 4; i < 8; i++)
		if (!strchr("0123456789ABCDEF", name[i]))
			return false;
	return name[8] == '-' && !strcmp(name + 9, EFI_GLOBAL_GUID);
}

/*
 * The description of a load option is UTF-16LE; it starts after the 4 byte
 * efivarfs attributes, the 4 byte option attributes and the 2 byte path
 * length. Compare it with @want, character by character.
 */
static bool description_is(const uint8_t *buf, size_t len, const char *want) {
	const size_t off = 4 + 4 + 2, n = strlen(want);

	if (len < off + 2 * (n + 1))
		return false;
	for (size_t i = 0; i < n; i++)
		if (buf[off + 2 * i] != (uint8_t)want[i] || buf[off + 2 * i + 1])
			return false;
	return !buf[off + 2 * n] && !buf[off + 2 * n + 1];
}

bool fpal_windows_installed(const char *efivars_dir) {
	char path[512];
	uint8_t buf[512];
	struct dirent *e;
	bool found = false;
	DIR *d = opendir(efivars_dir);

	if (!d)
		return false;
	while (!found && (e = readdir(d)) != NULL) {
		ssize_t got;
		int fd;

		if (!is_boot_entry(e->d_name))
			continue;
		if (snprintf(path, sizeof(path), "%s/%s", efivars_dir, e->d_name) >=
		    (int)sizeof(path))
			continue;
		fd = open(path, O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
		if (fd < 0)
			continue;
		got = read(fd, buf, sizeof(buf));
		close(fd);
		if (got > 0)
			found = description_is(buf, (size_t)got, WINDOWS_ENTRY);
	}
	closedir(d);
	return found;
}
