#!/bin/sh
# SPDX-License-Identifier: GPL-2.0
# Copyright (C) 2027 baoarm & Claude
# usage: sudo sh install.sh [--yes | --remove]
set -e
cd "$(dirname "$0")"
die() { echo "error: $*" >&2; exit 1; }
[ "$(id -u)" = 0 ] || die "run as root (sudo)"
export PATH=$PATH:/usr/sbin:/sbin

if [ "$1" = --remove ]; then
	systemctl disable tv360-vdec 2>/dev/null || true
	dkms remove tv360_vdec_tee/1.0 --all >/dev/null 2>&1 || true
	rm -rf /usr/src/tv360_vdec_tee-1.0 /usr/local/lib/tv360-vdec /usr/local/sbin/tv360-vdec /etc/systemd/system/tv360-vdec.service \
		/etc/udev/rules.d/73-tv360-vdec.rules /usr/share/chromium/extensions/tv360-youtube-h264
	systemctl daemon-reload
	echo "Removed. /etc/modprobe.d/tv360-vdec.conf stays: it keeps the decoder driver, which cannot work without this package, from loading."
	echo "Reboot to finish."
	exit 0
fi

tr '\0' '\n' < /proc/device-tree/compatible | grep -qx amlogic,g12a || die "this is not an Amlogic G12A (S905X2) board"
for i in gcc patch dkms make; do command -v $i >/dev/null || die "$i is missing (apt install gcc patch dkms make)"; done
[ -d "/lib/modules/$(uname -r)/build" ] || die "no kernel headers for $(uname -r)"
find "/lib/modules/$(uname -r)" -name 'meson_vdec_core.ko*' -o -name 'meson-vdec-core.ko*' | grep -q . ||
	die "this kernel has no meson-vdec-core module (a Libre Computer 7.4 kernel is needed)"
for i in video_ucode.bin 526fc4fc-7ee6-4a12-96e3-83da9565bce8.ta; do
	[ -s "rom/$i" ] || die "rom/$i is missing: run  python3 extract-rom.py <dump of your own box>"
done

if [ "$1" != --yes ]; then
	cat <<-T
	On every boot the vendor TEE rewrites block 0 of the eMMC RPMB area with the same content.
	This cannot be avoided: the TEE does not accept the video firmware without it. Any other RPMB
	write is blocked. Tested on one board model only. You do this at your own risk.
	T
	printf 'Type yes to install: '; read -r a; [ "$a" = yes ] || die "not installed"
fi
sh cai.sh
echo "Installed. Reboot, then: systemctl status tv360-vdec"
