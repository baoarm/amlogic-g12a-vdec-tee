# amlogic-g12a-vdec-tee

Hardware video decoding (H.264, HEVC, VP9) on Amlogic S905X2 (G12A) boxes whose vendor TEE refuses video firmware loaded by Linux. It works with the `meson-vdec` driver of the Libre Computer 7.4 kernel. No new kernel or U-Boot is needed.

[Tiếng Việt](README.vi.md)

Tested on: SDMC DV8535 (S905X2, 2 GB), Raspberry Pi OS 13 arm64, kernel `7.4.0-lc-arm64-04649`. Nothing else has been tested.

| Codec | 2560x1440, hardware | CPU only | Output |
|---|---|---|---|
| H.264 | 73 fps | 58 fps | bit-exact |
| HEVC | 76 fps | 39 fps | 8-bit: bit-exact. 10-bit: 8-bit output, at most 1 level off |
| VP9 | 146 fps | 66 fps | bit-exact |

## Read this first

- **On every boot the TEE rewrites block 0 of the eMMC RPMB area, with the same content.** It does not accept the firmware otherwise. Every other RPMB write, including key programming, is blocked.
- **A box with a replaced eMMC or SoC will most likely not work.** We tested one: the TEE rejects its RPMB and the service log shows `session 0xf0100003`. An emulated, empty RPMB fails the same way, because the TEE does not program a key, so a brand-new eMMC is not expected to help. Video is then decoded on the CPU.
- If any step fails, the driver is not loaded and programs decode on the CPU.
- No vendor file is included. You need two files from the ROM of your own box.

## Install

Needs `gcc`, `make`, `patch`, `dkms`, `python3` and the kernel headers; `debugfs` or `fsck.erofs` for the extraction.

```
python3 extract-rom.py /path/to/emmc-dump.img   # or super.img, vendor.img, a vendor directory
sudo sh install.sh
sudo reboot
systemctl status tv360-vdec
```

Test: `ffmpeg -c:v h264_v4l2m2m -i video.mp4 -f null -` (also `hevc_v4l2m2m`, `vp9_v4l2m2m`).
Remove: `sudo sh install.sh --remove`

## Limits

- One video at a time. A second program gets `EBUSY`.
- Up to 2560x1440. 4K is unreliable because the CMA pool is too small.
- VP9 width and height must be multiples of 8 (854x480 is rejected). Compressed frames over 1 MB are rejected.
- Chromium plays H.264 and VP9 in hardware, but not HEVC. The included extension tells web pages not to send HEVC, and asks YouTube for H.264.
- Not supported: MPEG-2, MPEG-4, H.263, MJPEG, AV1, encoding.

## How it works

`nguon/module/tv360_vdec_tee.c` hooks the stock driver with ftrace:

- The firmware is loaded with the TEE call `0xb200000f` instead of the decoder's own DMA. The signed package is handed to the TEE once per boot.
- Interrupts are ignored until the firmware is loaded. The stock driver can take a spurious interrupt after the VDEC_1 clock is on but before its power is; the handler then writes to an unpowered block and the SoC hangs. `/sys/module/tv360_vdec_tee/parameters/ngat_som` counts the interrupts ignored.
- VP9/HEVC line alignment is 32 bytes. With the driver's 64, this chip doubles the line pitch and writes past the end of the buffer.
- HEVC parameters and reference lists are read in the layout of the TEE's firmware version.

Comments and log messages are in Vietnamese.

## License

Copyright (C) 2027 baoarm & Claude. GPL-2.0: you may copy, change and republish this, as long as you keep the copyright and license notices and provide the source. `nguon/optee_client-4.5.0.tar.gz` is [OP-TEE client](https://github.com/OP-TEE/optee_client), BSD-2-Clause. Not affiliated with Amlogic, SDMC or Libre Computer.
