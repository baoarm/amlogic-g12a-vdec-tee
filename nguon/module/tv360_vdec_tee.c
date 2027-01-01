// SPDX-License-Identifier: GPL-2.0
// Copyright (C) 2027 baoarm & Claude
/*
 * meson-vdec + TEE Amlogic (G12A): thay lan Linux tu chep firmware vao bo giai ma bang SMC nho TEE chep
 * (TEE phai co goi video_ucode.bin truoc). Dung ftrace:
 *   amvdec_session_firmware / amvdec_request_firmware  -> nho ten firmware driver vua xin
 *   amvdec_write_dos(IMEM_DMA_CTRL, START)             -> SMC 0xb200000f(chi so firmware, loi, swap=0)
 *   amvdec_write_dos(AV_SCRATCH_G) cua H.264           -> bo: TEE da dat dia chi phan firmware mo rong
 *   amvdec_write_dos(SAO_CTRL1)                        -> can dong 32 byte (xem duoi)
 * Loi HEVC (VP9/HEVC) cua S905X2: can dong 64 byte (driver dat) lam buoc dong GAP DOI -> hinh sai va ghi tran bo dem.
 * Dat 32 byte thi buoc dong = ALIGN(rong, 32); moc vdec_try_fmt_common bao lai cho ung dung khi khac ALIGN(rong, 64).
 * Treo box khi mo H.264: vua bat xung cho VDEC1 thi co the co ngat gia, vdec_isr() cua driver ghi thanh ghi VDEC1 luc khoi do
 * CHUA co nguon -> treo ca SoC. Bo ngat tu vdec_1_power_get() toi khi TEE nap xong firmware (truoc do khong the co ngat that).
 * Firmware khong co trong bang duoi: de driver tu ghi (TEE se bo qua, khong giai ma duoc).
 */
#include <linux/arm-smccc.h>
#include <linux/firmware.h>
#include <linux/ftrace.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/kprobes.h>
#include <linux/module.h>
#include <linux/string.h>
#include <linux/videodev2.h>

#define SMC_LOAD_VIDEO_FW	0xb200000f
#define DMA_START		BIT(15)
#define VDEC1_DMA		0x0d00
#define HCODEC_DMA		0x4d00
#define HEVC_DMA		0xcd00
#define HEVC_MPSR		0xcc04
#define AV_SCRATCH_G		0x2740
#define SAO_CTRL1		0xd808
#define SAO_Y_START		0xd82c
#define SAO_C_START		0xd834
#define SAO_C_WPTR		0xd840

static bool tee = true;	module_param(tee, bool, 0644);
static bool log;	module_param(log, bool, 0644);
static bool hevc_chay = true;	module_param(hevc_chay, bool, 0644);	/* 0: nap nhung khong cho loi HEVC chay (do loi) */
static int ep = -1;	module_param(ep, int, 0644);			/* ep chi so firmware (do loi) */

/* chi so: media_modules firmware_type.h; loi: 0 = VDEC1, 2 = HEVC, 3 = HCODEC */
static const struct { const char *ten; int so, loi; } bang[] = {
	{ "_enc_cabac",	22, 3 },
	{ "_h264_enc",	20, 3 },
	{ "_jpeg_enc",	21, 3 },
	{ "_h264_mvc",	14, 0 },
	{ "g12a_h264",	11, 0 },
	{ "_mpeg12",	 0, 0 },
	{ "_mpeg4_5",	 3, 0 },
	{ "_h263",	 4, 0 },
	{ "_mjpeg",	 5, 0 },
	{ "_avs",	10, 0 },
	{ "_hevc",	17, 2 },
	{ "_vp9",	19, 2 },
};
static char fw_gma[64], fw_mhoa[64];	/* ten firmware giai ma / ma hoa driver vua xin */
static struct firmware **pfw;	/* bien fw cua ham dang nap trong driver */
static bool da_nap_h264;
static bool cam_ngat;		/* dang bat nguon VDEC1, chua co firmware: bo moi ngat */
static uint ngat_som;	module_param(ngat_som, uint, 0444);	/* so ngat gia da bo = so lan suyt treo */
static void *sess_hevc;		/* phien dang dung loi HEVC (VP9/HEVC) = phien nap firmware gan nhat */
static u32 rong, cao, y_dau;	/* co hinh cua phien do: amvdec_src_change[_cropped]() */
/* ung dung cua tung phien dung NV12 mot mat phang (Y va mau lien nhau)? Chon dinh dang truoc khi nap firmware nen nho theo phien */
static struct { void *sess; bool mot_mp; } phien[16];
static int phien_ke;
static int tim_phien(void *sess)
{
	int i;

	for (i = 0; i < ARRAY_SIZE(phien); i++)
		if (phien[i].sess == sess)
			return i;
	return -1;
}
static bool mot_mp(void)
{
	int i = tim_phien(sess_hevc);

	return i >= 0 && phien[i].mot_mp;
}

struct amvdec_core { void __iomem *dos_base; };	/* truong dau cua struct that */

static void hook(struct amvdec_core *core, u32 reg, u32 val)
{
	void __iomem *b = core->dos_base;
	struct arm_smccc_res r;
	const char *fw = reg == HCODEC_DMA ? fw_mhoa : fw_gma;
	int i;

	if (tee && (val & DMA_START) && (reg == VDEC1_DMA || reg == HEVC_DMA || reg == HCODEC_DMA)) {
		for (i = 0; i < ARRAY_SIZE(bang); i++)
			if (strstr(fw, bang[i].ten) && !strstr(fw, "/lc_"))
				break;
		if (i < ARRAY_SIZE(bang)) {
			if (log)
				pr_info("%s: loi %#x, SMC firmware %d loi %d ...\n", fw, reg, ep < 0 ? bang[i].so : ep, bang[i].loi);
			arm_smccc_smc(SMC_LOAD_VIDEO_FW, ep < 0 ? bang[i].so : ep, bang[i].loi, 0, 0, 0, 0, 0, &r);
			if (r.a0 || log)
				pr_info("%s: TEE tra %#lx, CTRL=%#x\n", fw, r.a0, readl(b + reg));
			WRITE_ONCE(cam_ngat, false);
			if (reg == VDEC1_DMA)
				da_nap_h264 = bang[i].so == 11 && !r.a0;
			/* HEVC trong TEE la ban 36 KiB cua Amlogic (12 o tile_width), ban Linux 16 KiB chi co 8:
			 * driver chon cach doc tham so theo co tep -> bao dung co */
			if (bang[i].so == 17 && !r.a0 && pfw && *pfw)
				(*pfw)->size = 36864;
			pfw = NULL;
			return;
		}
		pr_warn("%s: khong biet so firmware trong TEE\n", fw);
	}
	if (tee && da_nap_h264 && reg == AV_SCRATCH_G)
		return;
	if (reg == HEVC_MPSR && val) {
		if (log)
			pr_info("HEVC_MPSR=%u %s\n", val, hevc_chay ? "" : "(bi chan)");
		if (!hevc_chay)
			return;
	}
	if (reg == SAO_Y_START)
		y_dau = val;
	/* NV12 mot mat phang: driver dat mau sau Y da lam tron 64 KiB, ung dung doc ngay sau buoc_dong x cao */
	if ((reg == SAO_C_START || reg == SAO_C_WPTR) && mot_mp())
		val = y_dau + ALIGN(rong, 32) * ALIGN(cao, 32);
	if (reg == SAO_CTRL1)
		val = (val & ~0xc000) | 0x4000;
	writel_relaxed(val, b + reg);	/* = than ham goc tren G12A */
}

static void notrace cb(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	ftrace_regs_set_instruction_pointer(fregs, (unsigned long)hook);
}
static void notrace nho_ten(unsigned long n)
{
	if (n)
		strscpy(strstr((const char *)n, "_enc") ? fw_mhoa : fw_gma, (const char *)n, sizeof(fw_gma));
}
static void notrace cb_session(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	pfw = (void *)ftrace_regs_get_argument(fregs, 1);
	nho_ten(ftrace_regs_get_argument(fregs, 2));
	if (strstr(fw_gma, "_hevc") || strstr(fw_gma, "_vp9"))
		sess_hevc = (void *)ftrace_regs_get_argument(fregs, 0);	/* (sess, &fw, ten, dev, &ret) */
}
static void notrace cb_request(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	nho_ten(ftrace_regs_get_argument(fregs, 1));	/* (&fw, ten, dev) */
}

static void notrace cb_rong(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	if ((void *)ftrace_regs_get_argument(fregs, 0) != sess_hevc)
		return;
	rong = ftrace_regs_get_argument(fregs, 1);
	cao = ftrace_regs_get_argument(fregs, 2);
}
static void notrace cb_rong2(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	if ((void *)ftrace_regs_get_argument(fregs, 0) != sess_hevc)	/* (sess, rong, cao, rong_ma, cao_ma, dpb) */
		return;
	rong = ftrace_regs_get_argument(fregs, 3);
	cao = ftrace_regs_get_argument(fregs, 4);
}

/*
 * HEVC: firmware cua TEE (2021) ghi danh sach anh tham chieu CUR_RPS kieu co long-term (bit 13 = dung, 12 = dau),
 * driver Linux doc kieu firmware cu (bit 14 = dung, 13 = dau) -> doi ngay truoc khi codec_hevc_apply_rps() doc.
 * RPM_OFF = cho cua rpm_param trong struct codec_hevc; kiem lai bang co hinh truoc khi sua.
 */
#define RPM_OFF	0x744
static void notrace cb_rps(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	u16 *rpm = (u16 *)(ftrace_regs_get_argument(fregs, 0) + RPM_OFF);
	int i;

	if (!tee)
		return;
	if (rpm[23] != rong || rpm[24] != cao) {
		pr_warn_once("HEVC: tham so khong dung cho (%ux%u, can %ux%u)\n", rpm[23], rpm[24], rong, cao);
		return;
	}
	for (i = 0; i < 16 && rpm[i] != 0x8000; i++)
		rpm[i] = (rpm[i] & 0x2000) << 1 | (rpm[i] & 0x1000 ? 0x3000 : 0) | (rpm[i] & 0xfff);
}

/* vdec_try_fmt_common(sess, size, f): moi lan ung dung hoi/dat dinh dang hinh ra */
struct tham_so { void *sess; struct v4l2_format *f; };
static int fmt_vao(struct kretprobe_instance *ri, struct pt_regs *regs)
{
	struct tham_so *t = (void *)ri->data;

	t->sess = (void *)regs->regs[0];
	t->f = (void *)regs->regs[2];
	return 0;
}
static int fmt_ra(struct kretprobe_instance *ri, struct pt_regs *regs)
{
	struct tham_so *t = (void *)ri->data;
	struct v4l2_pix_format_mplane *mp = &t->f->fmt.pix_mp;
	int i;

	if (!regs_return_value(regs) || t->f->type != V4L2_BUF_TYPE_VIDEO_CAPTURE_MPLANE)
		return 0;
	i = tim_phien(t->sess);
	if (i < 0) {
		i = phien_ke++ % ARRAY_SIZE(phien);
		phien[i].sess = t->sess;
	}
	phien[i].mot_mp = mp->num_planes == 1 && mp->plane_fmt[0].bytesperline;
	if (t->sess != sess_hevc)
		return 0;
	for (i = 0; i < mp->num_planes && i < 2; i++)
		if (mp->plane_fmt[i].bytesperline == ALIGN(rong, 64))
			mp->plane_fmt[i].bytesperline = ALIGN(rong, 32);
	return 0;
}
static struct kretprobe krp = {
	.kp.symbol_name = "vdec_try_fmt_common",
	.entry_handler = fmt_vao, .handler = fmt_ra, .data_size = sizeof(struct tham_so), .maxactive = 8,
};
static bool krp_bat;

/* Firmware rieng cua Libre Computer (lc_*) khong co chu ky -> TEE khong nap: bao "chua cai" de driver dung ban Amlogic */
static int khong_lc(const struct firmware **f, const char *ten, struct device *dev)
{
	*f = NULL;
	return -ENOENT;
}
static void notrace cb_lc(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	const char *ten = (void *)ftrace_regs_get_argument(fregs, 1);

	if (tee && ten && strstr(ten, "/lc_"))
		ftrace_regs_set_instruction_pointer(fregs, (unsigned long)khong_lc);
	else
		nho_ten((unsigned long)ten);
}

static void notrace cb_bat(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	if (tee)
		WRITE_ONCE(cam_ngat, true);
}
static irqreturn_t bo_ngat(int irq, void *data)
{
	ngat_som++;
	return IRQ_HANDLED;
}
static void notrace cb_isr(unsigned long ip, unsigned long parent, struct ftrace_ops *op, struct ftrace_regs *fregs)
{
	if (READ_ONCE(cam_ngat))
		ftrace_regs_set_instruction_pointer(fregs, (unsigned long)bo_ngat);
}

static struct { const char *ten; struct ftrace_ops ops; bool bat; } moc[] = {
	{ "vdec_isr", { .func = cb_isr, .flags = FTRACE_OPS_FL_RECURSION | FTRACE_OPS_FL_IPMODIFY } },
	{ "vdec_1_power_get", { .func = cb_bat, .flags = FTRACE_OPS_FL_RECURSION } },
	{ "amvdec_session_firmware", { .func = cb_session, .flags = FTRACE_OPS_FL_RECURSION } },
	{ "amvdec_request_firmware", { .func = cb_request, .flags = FTRACE_OPS_FL_RECURSION } },
	{ "amvdec_request_firmware_nowarn", { .func = cb_lc, .flags = FTRACE_OPS_FL_RECURSION | FTRACE_OPS_FL_IPMODIFY } },
	{ "amvdec_src_change", { .func = cb_rong, .flags = FTRACE_OPS_FL_RECURSION } },
	{ "amvdec_src_change_cropped", { .func = cb_rong2, .flags = FTRACE_OPS_FL_RECURSION } },
	{ "codec_hevc_apply_rps", { .func = cb_rps, .flags = FTRACE_OPS_FL_RECURSION } },
	{ "amvdec_write_dos", { .func = cb, .flags = FTRACE_OPS_FL_RECURSION | FTRACE_OPS_FL_IPMODIFY } },
};

static void go(void)
{
	int i;

	if (krp_bat)
		unregister_kretprobe(&krp);
	for (i = ARRAY_SIZE(moc) - 1; i >= 0; i--)
		if (moc[i].bat) {
			unregister_ftrace_function(&moc[i].ops);
			ftrace_free_filter(&moc[i].ops);
		}
}

static int __init vao(void)
{
	char ten[40];
	int i, ret;

	for (i = 0; i < ARRAY_SIZE(moc); i++) {
		strscpy(ten, moc[i].ten, sizeof(ten));
		ret = ftrace_set_filter(&moc[i].ops, ten, strlen(ten), 1) ?: register_ftrace_function(&moc[i].ops);
		if (ret) {
			pr_err("khong gan duoc %s (%d)\n", ten, ret);
			ftrace_free_filter(&moc[i].ops);
			go();
			return ret;
		}
		moc[i].bat = true;
	}
	ret = register_kretprobe(&krp);
	if (ret) {
		pr_err("khong gan duoc %s (%d)\n", krp.kp.symbol_name, ret);
		go();
		return ret;
	}
	krp_bat = true;
	return 0;
}
module_init(vao);
module_exit(go);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("baoarm & Claude");
MODULE_DESCRIPTION("meson-vdec nap firmware qua TEE Amlogic (G12A)");
