// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
// LD_PRELOAD cho tee-supplicant: chi cho DOC RPMB, va ghi lai khoi 0 khi noi dung trung y ban vua doc.
// Cam: nap khoa (1), ghi dia chi khac, ghi noi dung khac, ghi nhieu khoi, moi thu con lai.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <linux/ioctl.h>
#include <linux/mmc/ioctl.h>
// khung RPMB 512 byte: 228 du lieu(256), 500 so dem, 504 dia chi, 506 so khoi, 508 ket qua, 510 loai
#define U16(d, o) ((d)[o] << 8 | (d)[(o) + 1])
static uint8_t k0[256];
static int co_k0;
static const uint8_t *khung(const struct mmc_ioc_cmd *c) { return (const uint8_t *)(uintptr_t)c->data_ptr; }
static int cho(const struct mmc_ioc_cmd *c, uint64_t n)
{
	for (uint64_t i = 0; i < n; i++) {
		const uint8_t *d = khung(&c[i]); int t;
		if (!c[i].write_flag) { if (c[i].opcode == 18 || (c[i].opcode == 8 && n == 1)) continue; return 0; }
		if (c[i].opcode != 25 || c[i].blksz != 512 || c[i].blocks != 1 || !d) return 0;
		t = U16(d, 510);
		if (i == 0 && (t == 2 || t == 4)) continue;
		if (i == 0 && t == 3 && n == 3 && co_k0 && U16(d, 504) == 0 && U16(d, 506) == 1 && !memcmp(d + 228, k0, 256)) continue;
		if (i == 1 && t == 5 && n == 3 && U16(khung(&c[0]), 510) == 3) continue;
		return 0;
	}
	return 1;
}
int ioctl(int fd, unsigned long rq, ...)
{
	static int (*real)(int, unsigned long, ...); va_list a; void *p; int r;
	if (!real) real = dlsym(RTLD_NEXT, "ioctl");
	va_start(a, rq); p = va_arg(a, void *); va_end(a);
	if (rq == MMC_IOC_CMD && !cho(p, 1)) goto cam;
	if (rq != MMC_IOC_MULTI_CMD) return real(fd, rq, p);
	struct mmc_ioc_multi_cmd *m = p;
	if (!cho(m->cmds, m->num_of_cmds)) goto cam;
	r = real(fd, rq, p);
	if (!r && m->num_of_cmds == 2 && m->cmds[0].write_flag && U16(khung(&m->cmds[0]), 510) == 4 && !m->cmds[1].write_flag && m->cmds[1].blocks == 1) {
		const uint8_t *d = khung(&m->cmds[1]);
		if (U16(d, 510) == 0x400 && !U16(d, 508) && !U16(d, 504) && !U16(khung(&m->cmds[0]), 504)) { memcpy(k0, d + 228, 256); co_k0 = 1; }
	}
	return r;
cam:	fprintf(stderr, "DA CAM mot lenh RPMB\n"); errno = EPERM; return -1;
}
