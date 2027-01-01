// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
// Chromium thay box co HEVC phan cung nen bao "phat duoc", nhung bo phat V4L2 cua no khong lam HEVC -> loi.
// Tra loi "khong" de trang web gui loai khac. (HEVC van chay phan cung trong ffmpeg, mpv.)
(() => {
  const bo = t => /hvc1|hev1/i.test(t || "");
  if (self.MediaSource) {
    const ms = MediaSource.isTypeSupported.bind(MediaSource);
    MediaSource.isTypeSupported = t => !bo(t) && ms(t);
  }
  const cp = HTMLMediaElement.prototype.canPlayType;
  HTMLMediaElement.prototype.canPlayType = function (t) { return bo(t) ? "" : cp.call(this, t); };
  const mc = navigator.mediaCapabilities;
  if (!mc) return;
  const di = mc.decodingInfo.bind(mc);
  mc.decodingInfo = c => c && c.video && bo(c.video.contentType)
    ? Promise.resolve({ supported: false, smooth: false, powerEfficient: false }) : di(c);
})();
