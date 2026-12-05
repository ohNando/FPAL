// SPDX-License-Identifier: Apache-2.0
/*
 * Telling from the UEFI boot entries whether Windows is installed, on a fake
 * efivarfs directory.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "../tools/dualboot.h"
#include "t.h"

#define GUID "8be4df61-93ca-11d2-aa0d-00e098032b8c"

static char dir[64];

/* An efivarfs boot entry: attributes, option attributes, path length, name. */
static void entry(const char *file, const char *desc) {
	char path[160];
	unsigned char buf[256] = { 0x07, 0, 0, 0, 0x01, 0, 0, 0, 0x74, 0 };
	size_t len = 10;
	FILE *f;

	for (const char *c = desc; *c; c++) {
		buf[len++] = (unsigned char)*c;
		buf[len++] = 0;
	}
	buf[len++] = 0;
	buf[len++] = 0;
	memcpy(buf + len, "\x04\x01\x2a\x00", 4); /* the device path follows */
	len += 4;
	snprintf(path, sizeof(path), "%s/%s", dir, file);
	f = fopen(path, "wb");
	T_CHECK(f != NULL);
	if (f) {
		fwrite(buf, 1, len, f);
		fclose(f);
	}
}

static void clear(void) {
	static const char *const files[] = {
		"Boot0000-" GUID, "Boot0001-" GUID, "Boot0002-" GUID,
		"Boot0003-" GUID, "Boot0004-12345678-93ca-11d2-aa0d-00e098032b8c",
		"BootOrder-" GUID, "Bootxyz1-" GUID,
	};
	char path[160];

	for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
		snprintf(path, sizeof(path), "%s/%s", dir, files[i]);
		unlink(path);
	}
}

static void test_linux_only(void) {
	clear();
	entry("Boot0001-" GUID, "Fedora");
	entry("Boot0002-" GUID, "UEFI OS");
	T_CHECK(!fpal_windows_installed(dir));
}

static void test_dual_boot(void) {
	clear();
	entry("Boot0002-" GUID, "Fedora");
	entry("Boot0000-" GUID, "Windows Boot Manager");
	T_CHECK(fpal_windows_installed(dir));
}

/* Only the exact name counts, only in a Boot#### entry of the global GUID. */
static void test_lookalikes(void) {
	clear();
	entry("Boot0001-" GUID, "Windows Boot Manager 2");
	entry("Boot0002-" GUID, "Windows Boot Manage");
	entry("Boot0004-12345678-93ca-11d2-aa0d-00e098032b8c",
	      "Windows Boot Manager");
	entry("BootOrder-" GUID, "Windows Boot Manager");
	entry("Bootxyz1-" GUID, "Windows Boot Manager");
	T_CHECK(!fpal_windows_installed(dir));
}

static void test_short_and_missing(void) {
	char path[160];
	FILE *f;

	clear();
	snprintf(path, sizeof(path), "%s/Boot0003-" GUID, dir);
	f = fopen(path, "wb");
	T_CHECK(f != NULL);
	if (f) {
		fwrite("\x07\0\0\0\x01\0", 1, 6, f);
		fclose(f);
	}
	T_CHECK(!fpal_windows_installed(dir));
	T_CHECK(!fpal_windows_installed("/nonexistent/efivars"));
}

int main(void) {
	char tmpl[] = "/tmp/fpal-efivars-XXXXXX";

	if (!mkdtemp(tmpl)) {
		perror("mkdtemp");
		return 1;
	}
	snprintf(dir, sizeof(dir), "%s", tmpl);

	T_RUN(test_linux_only);
	T_RUN(test_dual_boot);
	T_RUN(test_lookalikes);
	T_RUN(test_short_and_missing);

	clear();
	rmdir(dir);
	return T_DONE();
}
