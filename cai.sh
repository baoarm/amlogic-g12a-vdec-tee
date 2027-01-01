#!/bin/sh
# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2027 baoarm & Claude
# Cai giai ma H.264/HEVC/VP9 phan cung. Chay bang root tren box hoac trong chroot dong goi: sh cai.sh [ten kernel]
set -e
cd "$(dirname "$0")"; K=${1:-$(uname -r)}; D=/usr/local/lib/tv360-vdec; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
export PATH=$PATH:/usr/sbin:/sbin
mkdir -p $D/ta; cp rom/video_ucode.bin $D/; cp rom/*.ta $D/ta/
tar xzf nguon/optee_client-4.5.0.tar.gz -C "$T"; C=$T/optee_client-4.5.0
patch -s $C/tee-supplicant/src/rpmb.c < nguon/optee_client-4.5.0_rpmb_chi_doc.patch
F="-O2 -Wall -D_GNU_SOURCE -DDEBUGLEVEL_1 -I$C/public -I$C/libteec/include -I$C/libteeacl/include"
# RPMB_EMU khong dat = dung RPMB that (ban cua Debian chi gia lap)
( cd $C/tee-supplicant; gcc $F -DBINARY_PREFIX='"tsup"' -DTEEC_LOAD_PATH='"/lib"' -DTEE_FS_PARENT_PATH='"/run/tv360-vdec"' -DCFG_TEE_FS_PARENT_PATH='"/run/tv360-vdec"' -I. -Isrc \
	$(ls src/*.c | grep -vE "prof|plugin|sock|ftrace") ../libteec/src/teec_trace.c -o $D/tsup -lpthread )
gcc $F -DBINARY_PREFIX='"nap"' nguon/nap.c $C/libteec/src/tee_client_api.c $C/libteec/src/teec_trace.c -o $D/nap -lpthread
gcc -O2 -Wall -shared -fPIC nguon/chi_doc.c -o $D/chi_doc.so -ldl
gcc -O2 -Wall -shared -fPIC nguon/thu_cam_gia.c -o $D/thu_cam_gia.so
gcc -O2 -Wall nguon/thu_cam_ghi.c -o $D/thu_cam_ghi
LD_PRELOAD="$D/chi_doc.so $D/thu_cam_gia.so" $D/thu_cam_ghi 2>/dev/null | tail -1
cp nguon/optee.dtbo $D/
mkdir -p /usr/src/tv360_vdec_tee-1.0; cp nguon/module/* /usr/src/tv360_vdec_tee-1.0/
dkms remove tv360_vdec_tee/1.0 --all >/dev/null 2>&1 || true
dkms install tv360_vdec_tee/1.0 -k "$K"
cp -r --no-preserve=ownership goi/. /; chmod 755 /usr/local/sbin/tv360-vdec
rm -rf /etc/modprobe.d/tv360-khong-vdec.conf /usr/share/chromium/extensions/tv360-youtube-vp9
systemctl enable tv360-vdec
