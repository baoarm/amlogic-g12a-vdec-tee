// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
// nap goi video_ucode.bin (da ky) vao TEE, y het libtee_load_video_fw.so cua ROM: TA VideoFW, lenh 0
#include <stdio.h>
#include <stdlib.h>
#include <tee_client_api.h>
int main(int c, char **v)
{
	static const TEEC_UUID u = { 0x526fc4fc, 0x7ee6, 0x4a12, { 0x96, 0xe3, 0x83, 0xda, 0x95, 0x65, 0xbc, 0xe8 } };
	TEEC_Context x; TEEC_Session s; TEEC_Operation o = { 0 }; TEEC_Result r; uint32_t g = 0;
	FILE *f = fopen(v[1], "rb"); long n; unsigned char *b;
	if (!f) return 1;
	fseek(f, 0, SEEK_END); n = ftell(f); rewind(f); b = malloc(n); if (fread(b, 1, n, f) != n) return 1;
	r = TEEC_InitializeContext(NULL, &x); printf("context 0x%x\n", r); if (r) return 2;
	r = TEEC_OpenSession(&x, &s, &u, TEEC_LOGIN_PUBLIC, NULL, NULL, &g); printf("session 0x%x origin %u\n", r, g); if (r) return 3;
	o.paramTypes = TEEC_PARAM_TYPES(TEEC_MEMREF_TEMP_INPUT, TEEC_MEMREF_TEMP_INPUT, TEEC_VALUE_INPUT, TEEC_NONE);
	o.params[0].tmpref.buffer = b + 256; o.params[0].tmpref.size = n - 256;
	o.params[1].tmpref.buffer = b; o.params[1].tmpref.size = 256;
	o.params[2].value.a = c > 2 ? strtoul(v[2], 0, 0) : 0;
	r = TEEC_InvokeCommand(&s, 0, &o, &g); printf("nap 0x%x origin %u (%ld byte)\n", r, g, n);
	TEEC_CloseSession(&s); TEEC_FinalizeContext(&x); return r ? 4 : 0;
}
