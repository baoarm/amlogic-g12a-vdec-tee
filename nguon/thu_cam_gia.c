// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
// eMMC GIA de thu bo chan: tra khoi 0 gia, khong dung phan cung
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <linux/ioctl.h>
#include <linux/mmc/ioctl.h>
int ioctl(int fd, unsigned long rq, ...)
{
	va_list a; va_start(a, rq); struct mmc_ioc_multi_cmd *m = va_arg(a, void *); va_end(a);
	if (rq == MMC_IOC_MULTI_CMD && ((uint8_t *)(uintptr_t)m->cmds[0].data_ptr)[511] == 4) {
		uint8_t *q = (void *)(uintptr_t)m->cmds[0].data_ptr, *d = (void *)(uintptr_t)m->cmds[1].data_ptr;
		memset(d, 0, 512); memset(d + 228, 0x42, 256); d[510] = 4; d[505] = q[505];
	}
	return 0;
}
