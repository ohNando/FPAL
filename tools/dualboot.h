/* SPDX-License-Identifier: Apache-2.0 */
/*
 * Is Windows installed next to Linux? On a dual-boot machine the Windows
 * driver of a Match-on-Chip sensor may delete, when Windows starts, every
 * finger it did not enroll itself (seen on the Egis 1c7a:0587 of an ASUS
 * Zenbook). The command line tool warns before it stores a new finger.
 */
#ifndef FPAL_TOOLS_DUALBOOT_H
#define FPAL_TOOLS_DUALBOOT_H

#include <stdbool.h>

/*
 * True if one of the UEFI boot entries (Boot####-<global guid>) in
 * @efivars_dir is the Windows Boot Manager. Only reads; false when the
 * directory is missing (a BIOS boot, or no efivarfs).
 */
bool fpal_windows_installed(const char *efivars_dir);

/* The warning, for the enroll command and the manage screen. */
#define FPAL_DUALBOOT_WARNING                                                  \
	"Windows is installed on this computer: when it starts, its driver "  \
	"may delete fingers it did not enroll. A finger enrolled in Windows " \
	"Hello and bound with 'fpal bind' is kept."

#endif /* FPAL_TOOLS_DUALBOOT_H */
