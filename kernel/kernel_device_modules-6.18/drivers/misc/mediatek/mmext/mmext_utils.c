// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/kernel.h>

#include "mmext_utils.h"

bool g_mmext_utils_debug;

int32_t mmext_utils_init(void)
{
	g_mmext_utils_debug = false;
	return 0;
}

int32_t mmext_utils_dump(char *buf, size_t size)
{
	int32_t len = 0;

	len += scnprintf(buf + len, size - len,
		"[MMEXT_UTILES]\n");
	len += scnprintf(buf + len, size - len,
		"    g_mmext_utils_debug=%d\n",
		g_mmext_utils_debug);
	return len;
}

void mmext_utils_debug_command(char *cmd)
{
	MMEXT_MSG("cmd:%s", cmd);
	if (strncmp(cmd, "debug_on", 8UL) == 0) {
		g_mmext_utils_debug = true;
		MMEXT_MSG("mmext_debug=%d", g_mmext_utils_debug);
	} else if (strncmp(cmd, "debug_off", 9UL) == 0) {
		g_mmext_utils_debug = false;
		MMEXT_MSG("mmext_debug=%d", g_mmext_utils_debug);
	} else {
		MMEXT_MSG("invalid debug command: %s",
			cmd != NULL ? cmd : "(empty)");
	}
}
