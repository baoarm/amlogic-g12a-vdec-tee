# amlogic-g12a-vdec-tee

Giải mã video H.264, HEVC, VP9 bằng phần cứng trên box Amlogic S905X2 (G12A) khi TEE của hãng không cho Linux nạp firmware video. Dùng driver `meson-vdec` của kernel Libre Computer 7.4, không cần đổi kernel hay U-Boot.

Đã thử trên: SDMC DV8535 (S905X2, 2 GB), Raspberry Pi OS 13 arm64, kernel `7.4.0-lc-arm64-04649`. Chưa thử máy khác.

## Đọc trước khi cài

- **Mỗi lần bật máy, TEE ghi lại khối 0 của vùng RPMB trong eMMC với đúng nội dung cũ.** Không có bước này TEE không nhận firmware. Mọi lệnh ghi RPMB khác, kể cả nạp khoá, đều bị chặn.
- **Box đã thay eMMC hoặc SoC nhiều khả năng không dùng được.** Đã thử một box như vậy: TEE không nhận RPMB, log dịch vụ báo `session 0xf0100003`. Thử RPMB giả lập còn trắng cũng lỗi y hệt vì TEE không tự nạp khoá, nên thay eMMC mới tinh cũng khó có tác dụng. Khi đó video được giải mã bằng CPU.
- Bước nào lỗi thì driver không nạp, chương trình giải mã bằng CPU như cũ.
- Repo không kèm file của hãng. Bạn cần 2 file lấy từ ROM của chính box mình.

## Cài

Cần `gcc`, `make`, `patch`, `dkms`, `python3`, kernel headers; `debugfs` hoặc `fsck.erofs` để trích file.

```
python3 extract-rom.py /duong/dan/dump-emmc.img   # hoặc super.img, vendor.img, thư mục vendor
sudo sh install.sh
sudo reboot
systemctl status tv360-vdec
```

Gỡ: `sudo sh install.sh --remove`

Giới hạn và cách hoạt động: xem [README tiếng Anh](README.md).

## Giấy phép

Copyright (C) 2027 baoarm & Claude. GPL-2.0: được sao chép, sửa, đăng lại, miễn là giữ nguyên ghi chú bản quyền, giấy phép và kèm mã nguồn.
