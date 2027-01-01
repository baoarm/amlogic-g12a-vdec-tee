// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
// YouTube hoi trinh duyet co phat duoc AV1, VP9 khong qua 3 ham nay -> tra loi "khong", YouTube gui H.264 (toi da 1080p).
(() => {
  const bo = t => /av01|vp0?9/i.test(t || "");
  const ms = MediaSource.isTypeSupported.bind(MediaSource);
  MediaSource.isTypeSupported = t => !bo(t) && ms(t);
  const cp = HTMLMediaElement.prototype.canPlayType;
  HTMLMediaElement.prototype.canPlayType = function (t) { return bo(t) ? "" : cp.call(this, t); };
  const mc = navigator.mediaCapabilities;
  const di = mc.decodingInfo.bind(mc);
  mc.decodingInfo = c => c && c.video && bo(c.video.contentType)
    ? Promise.resolve({ supported: false, smooth: false, powerEfficient: false }) : di(c);
})();
