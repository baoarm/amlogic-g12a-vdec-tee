// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <linux/mmc/ioctl.h>
static uint8_t q[1024], r[512]; static int sai;
static int gui(int t, int dc, int khoi, int nd, int n)
{
	struct mmc_ioc_multi_cmd *m = calloc(1, sizeof *m + 3 * sizeof(struct mmc_ioc_cmd));
	memset(q, 0, sizeof q); memset(r, 0, sizeof r); memset(q + 228, nd, 256); q[505] = dc; q[507] = khoi; q[511] = t; r[511] = 5;
	m->num_of_cmds = n;
	for (int i = 0; i < n; i++) { m->cmds[i].blksz = 512; m->cmds[i].blocks = 1; m->cmds[i].write_flag = i < n - 1; m->cmds[i].opcode = i < n - 1 ? 25 : 18; mmc_ioc_cmd_set_data(m->cmds[i], (uintptr_t)(i ? r : q)); }
	m->cmds[0].blocks = khoi;
	return ioctl(0, MMC_IOC_MULTI_CMD, m) == 0;
}
static void thu(const char *ten, int duoc, int mong) { printf("%-38s %-8s %s\n", ten, duoc ? "cho qua" : "CAM", duoc == mong ? "dung" : "SAI"); sai |= duoc != mong; }
int main(void)
{
	thu("ghi khoi 0 khi chua doc", gui(3, 0, 1, 0x42, 3), 0);
	thu("doc khoi 1", gui(4, 1, 1, 0, 2), 1);
	thu("ghi khoi 0 khi moi doc khoi 1", gui(3, 0, 1, 0x42, 3), 0);
	thu("doc khoi 0", gui(4, 0, 1, 0, 2), 1);
	thu("ghi khoi 0 dung noi dung cu", gui(3, 0, 1, 0x42, 3), 1);
	thu("ghi khoi 0 noi dung khac", gui(3, 0, 1, 0x43, 3), 0);
	thu("ghi khoi 1", gui(3, 1, 1, 0x42, 3), 0);
	thu("ghi 2 khoi", gui(3, 0, 2, 0x42, 3), 0);
	thu("nap khoa", gui(1, 0, 1, 0x42, 3), 0);
	thu("loai 5 dung mot minh", gui(5, 0, 1, 0, 3), 0);
	puts(sai ? "BO CHAN SAI" : "BO CHAN DUNG"); return sai;
}
