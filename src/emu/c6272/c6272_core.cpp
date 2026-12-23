//--------------------------------------------------------------------------------------------------
// File		: c6272_core.cpp
// Desc		: KING コア 
//--------------------------------------------------------------------------------------------------
#include "c6272_core.h"
#include "emu/clock_timing.h"
#include <math.h>

#include <stdio.h>


#define	C62EMU_KING_BG_TEST		(0)
//#define	C62EMU_KING_BG_TEST		(2)

// RAINBOW の表示テスト（c6261::Core / Machine::reset の設定とセット）。
// BG テストと同時には使えない。BG がKRAMのページ1を占有するため、C62EMU_KING_BG_TEST を 0 にする 
#define	C62EMU_KING_RAINBOW_TEST	(1)
//#define	C62EMU_KING_RAINBOW_FILE	"otae_railgun_2.rpic"
#define	C62EMU_KING_RAINBOW_FILE	"lb7.rpic"
#if (C62EMU_KING_RAINBOW_TEST == 1) && (C62EMU_KING_BG_TEST != 0)
#error "C62EMU_KING_RAINBOW_TEST needs C62EMU_KING_BG_TEST == 0 (c6272_core.cpp and c6261_core.cpp)"
#endif

namespace c62emu {
namespace c6272 {

// 割り込み出力になる、SR の割り込みステータス（D14-D10）。BUSY（D9）は含まない 
#define	C6272_SR_STAT_IRQ_ALL		(0x1f << 10)

#if C62EMU_KING_BG_TEST == 2
//--------------------------------------------------------------------------------------------------
// モード7風のテスト。CPUがラスター割り込みでやる、ラインごとの係数の書き込みの代わり。
// 地平線のラインHより下で、dz = L - H、床の奥行き z = 4000/dz、1ドットあたりのテクセル s = 40/dz。
// A = 256*s、B=C=D=0、Y0 = 床の行（奥行き＋カメラ位置）。X0 = BSX0 + 128 で画面中央を軸にする。
// Y1 は D=C=0 のため Y0 そのもの。空のラインは A=0 で、空の行（256-511）の1点を引く
//--------------------------------------------------------------------------------------------------
static u32 sTestLine;	// Bg の mRaster と同じ。onVsync で0、onHsync ごとに +1
static u32 sTestFrame;

static void TestMode7Line(Register *reg, u32 nextRaster)
{
	s32 L = (s32)nextRaster - C62EMU_VIDEO_TOP_LINE;
	if ((L < 0) || (L >= C62EMU_VIDEO_LINES)) {
		return;
	}
	const s32 horizon = 70;
	double t = sTestFrame;
	s32 sway = (s32)(60.0 + 50.0 * sin(t * 0.03));		// 画面中央のテクスチャX（128+sway-... ）の揺れ。BSX0 >= 0
	s32 a, y0;
	if (L <= horizon) {
		a = 0;
		y0 = 256 + L * 3;								// 空の行
	}
	else {
		double dz = (double)(L - horizon);
		double s = 40.0 / dz;
		a = (s32)(256.0 * s);
		if (a > 0x7fff) {
			a = 0x7fff;
		}
		double depth = 4000.0 / dz + t * 6.0;			// カメラが前へ進む
		y0 = (s32)depth & 255;
	}
	reg->writeRegL(C6272_REG_BG_BSX0, (u16)sway);
	reg->writeRegL(C6272_REG_BG_BSY0, 0);
	reg->writeRegL(C6272_REG_BG_AFINA, (u16)a);
	reg->writeRegL(C6272_REG_BG_AFINB, 0);
	reg->writeRegL(C6272_REG_BG_AFINC, 0);
	reg->writeRegL(C6272_REG_BG_AFIND, 0);
	reg->writeRegL(C6272_REG_BG_AFINX0, (u16)(sway + 128 + 0));
	reg->writeRegL(C6272_REG_BG_AFINY0, (u16)y0);
}
#endif



//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: ラスタライザ 
//			: KRレシーバー 
//			: KSレシーバー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(IKingRasterizer *r, IKbusReceiver *kr, IKbusReceiver *ks)
{
	// 破棄しちゃダメ 
	mRasterizer = r;
	mIrq = nullptr;
	mIrqOut = false;

	mReg = new Register();
	mBus = new Kbus(mReg, kr, ks);
	mBg = new Bg(mReg, mBus, r);
	mDot = 0;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mBg;
	delete mReg;
	delete mBus;
}
//--------------------------------------------------------------------------------------------------
// setIrqLine
// Desc		: 割り込み要求線をつなぐ。今の状態をすぐに伝える
// Param	: 要求線（破棄しない）。nullptr で外す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setIrqLine(IIrqLine *irq)
{
	mIrq = irq;
	mIrqOut = ((mReg->readStatusReg() & C6272_SR_STAT_IRQ_ALL) != 0);
	if (mIrq) {
		mIrq->setIrq(mIrqOut);
	}
}
//--------------------------------------------------------------------------------------------------
// attachScsi
// Desc		: SCSI コネクタにターゲットを挿す 
// Param	: ターゲット（破棄しない）
// Return	: true=成功、false=IDが使用済み 
//--------------------------------------------------------------------------------------------------
bool Core::attachScsi(IScsiTarget *target)
{
	return (mBus->attachScsi(target));
}
//--------------------------------------------------------------------------------------------------
// readSR
// Desc		: SR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 Core::readSR(u32 part)
{
	u32 sr = mReg->readStatusReg();
	if (part != 0) {

		// サブコード（D31-D24）を読むと、サブコード割り込みのステータスがクリアされる 
		mReg->CLR_SR_STAT_IRQ_SBCODE();
		UpdateIrq();
		return ((u16)(sr >> 16));
	}

	// ラスター割り込みのステータスは、RINT を下ろしたあとの読み出しでクリアされる。
	// RINT が立っているあいだは、ラスターごとにまた立つので、クリアしない 
	if ((mReg->getReg(C6272_REG_KR_CR) & C6272_KR_CR_RINT) == 0) {
		mReg->CLR_SR_STAT_IRQ_RASTER();
	}
	UpdateIrq();
	return ((u16)(sr & 0xffff));
}
//--------------------------------------------------------------------------------------------------
// writeAR
// Desc		: AR書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: レジスタアドレス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeAR(u32 part, u16 data)
{
	if (part == 0) {
		mReg->writeAddressReg(data);
	}
}
//--------------------------------------------------------------------------------------------------
// readDR
// Desc		: DR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 Core::readDR(u32 part)
{
	u16 data = (part == 0) ? ReadRegL() : ReadRegH();
	UpdateIrq();
	return (data);
}
//--------------------------------------------------------------------------------------------------
// writeDR
// Desc		: DR書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeDR(u32 part, u16 data)
{
	if (part == 0) {
		WriteRegL(data);
	}
	else {
		WriteRegH(data);
	}
	UpdateIrq();
}

//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	// クリア。0x00は不定 
	for (s32 i = 0x01; i < 0x62; i++) {
		mReg->setReg(i, 0);
	}

	// ステータスをクリア 
	mReg->clearSR();

	// SCSI（レジスタの初期値は Scsi::reset が持つ。ステータスレジスタをクリアした後に呼ぶ）
	mBus->reset();

	// BG面処理部をリセット 
	mBg->reset();

	// ステータスがクリアされたので、割り込み出力も下げる 
	UpdateIrq();

	// ドットカウンタをクリア 
	mDot = 0;

	// ここでadpを呼んでみる 
	{
		static u8 tmp[0x20000 * 2];

		FILE *fp = fopen("IYA1_16.ADP", "rb");
		if (fp) {
			u8 h[4];
			fseek(fp, 40, SEEK_SET);
			fread(h, 1, 4, fp);
			u32 size = h[0] | (h[1] << 8) | (h[2] << 16) | (h[3] << 24);
			if (size > sizeof(tmp)) {
				size = sizeof(tmp);
			}
			fseek(fp, 44, SEEK_SET);
			size = (u32)fread(tmp, 1, size, fp);
			fclose(fp);
			printf("adp_size=%d\n", size);

			// KRAMの書き込みアドレス設定 
			u32 n = size / 2;
			mReg->writeAddressReg(C6272_REG_KRAM_AWR);
			WriteRegL(0x0000);
			WriteRegH(0x0004);

			// KRAMに書き込む  
			mReg->writeAddressReg(C6272_REG_KRAM_DATA);
			for (u32 i = 0; i < n; i++) {
				WriteRegL((u16)(tmp[i * 2] | (tmp[i * 2 + 1] << 8)));
			}

			// KS設定 
			u32 div00 = 0;
			u32 div01 = 1;
			u32 div10 = 2;
			u32 div11 = 3;
			u32 div = div01 << C6272_KS_MODE_DIV_SHIFT;
			u32 start = 0;
			u32 end = n & ~0xff;
			u32 half = (end / 2) & ~0xff;
			mReg->setReg(C6272_REG_KRAM_PAGE, 0);
			mReg->setReg(C6272_REG_KS_START1, start >> 8);
			mReg->setReg(C6272_REG_KS_HALF1, half >> 6);
			mReg->setReg(C6272_REG_KS_END1, end);
			mReg->setReg(C6272_REG_KS_CR1, C6272_KS_CR_BUF_HALF | C6272_KS_CR_RING_BUF);
			mReg->setReg(C6272_REG_KS_MODE, div | C6272_KS_MODE_READ_EN2);

			printf("c6272::Core::reset: page=%x, start1=%x, half1=%x, end1=%x, cr1=%x, mode=%x, awr=%x\n",
				mReg->getReg(C6272_REG_KRAM_PAGE),
				mReg->getReg(C6272_REG_KS_START1),
				mReg->getReg(C6272_REG_KS_HALF1),
				mReg->getReg(C6272_REG_KS_END1),
				mReg->getReg(C6272_REG_KS_CR1),
				mReg->getReg(C6272_REG_KS_MODE),
				mReg->getReg(C6272_REG_KRAM_AWR));
		}
		else {
			printf("not found adp.\n");
		}
	}

#if C62EMU_KING_BG_TEST == 1
	// BG面のテスト表示（c6261::Core::reset の KING test とセット）
	//   データはKRAMのページ1に置き、BG転送ページ=1。ページ0はHuC6230（ADPCM）が使う
	//   BG0: 64K 内部ドット 256x256 ラスタ（Aバンク）。中央が抜け（Y=0）
	//   BG1: 64K 内部ドット 256x256 ラスタ（Bバンク）。縦縞とチェッカー（パレットは使わない。AuroraがVCEのパレットを占有するため）
	//   BG0 の優先度が高く、抜けの中に BG1 が見える
	{
		for (u32 y = 0; y < 256; y++) {
			for (u32 x = 0; x < 256; x++) {
				// BG0: Y=32..159 の横グラデーション、Uは縦、Vは横 
				bool hole = (x >= 64) && (x < 192) && (y >= 56) && (y < 184);
				u16 w = hole ? 0 : (u16)(((32 + (x >> 1)) << 8) | ((y >> 4) << 4) | ((x >> 4) & 0xf));
				mBus->write(1, (y << 8) | x, w);
			}
			// BG1: 縦縞（8ドット幅、Yが8段階）とチェッカー（8ドット、U/V）。Aurora（パレット512色を占有）と共存できるようダイレクトにする 
			for (u32 x = 0; x < 256; x++) {
				u32 stripe = (x >> 5) & 7;
				bool odd = (((x >> 3) ^ (y >> 3)) & 1) != 0;
				u32 yy = 0x28 + stripe * 0x1c;
				u32 uu = odd ? (stripe * 2) : 8;
				u32 vv = odd ? (15 - stripe * 2) : 8;
				mBus->write(1, 0x20000 | ((y << 8) | x), (u16)((yy << 8) | (uu << 4) | vv));
			}
		}

		// マイクロプログラム。スロット0-7=Aバンク（面0、CGオフセット0-7）、8-F=Bバンク（面1、CGオフセット0-7）
		u16 mp[16];
		for (s32 i = 0; i < 16; i++) {
			mp[i] = 0x100;	// NOP
		}
		for (u16 j = 0; j < 8; j++) {
			mp[j] = j;
		}
		for (u16 j = 0; j < 8; j++) {
			mp[8 + j] = (u16)((1 << 6) | j);
		}
		mReg->writeRegL(C6272_REG_BG_MPAR, 0);
		for (s32 i = 0; i < 16; i++) {
			mReg->writeRegL(C6272_REG_BG_MPDR, mp[i]);
			mBg->onWriteMicroData(mp[i]);
		}
		mReg->writeRegL(C6272_REG_BG_MPCR, C6272_BG_MPCR_MPSW);

		mReg->setReg(C6272_REG_KRAM_PAGE, C6272_KRAM_PAGE_BGP);

		// 面0=64K内部ドット(4)、面1=64K内部ドット(4)、優先度 面0=2、面1=1 
		mReg->writeRegL(C6272_REG_BG_MODE, (u16)(4 | (4 << 4)));
		mReg->writeRegL(C6272_REG_BG_PRI, (u16)(2 | (1 << 3)));
		mReg->writeRegL(C6272_REG_BG_CG0, 0);
		mReg->writeRegL(C6272_REG_BG_CG1, 0);
		mReg->writeRegL(C6272_REG_BG_SIZE0, 0x88);
		mReg->writeRegL(C6272_REG_BG_SIZE1, 0x88);
	}
#elif C62EMU_KING_BG_TEST == 2
	// BG0回転のテスト（モード7風）。ラインごとの係数は Core::onHsync（TestMode7Line）が書く
	//   BG0: 64K 内部ドット、256x512 のテクスチャをAバンクのページ1に置く
	//        行0-255=床（チェッカーと道）、行256-511=空（行ごとに色が違うグラデーション）
	//   主画面 256x512、副画面（SP=1）も同じデータで、範囲外は256x512で敷き詰める
	{
		for (u32 y = 0; y < 512; y++) {
			for (u32 x = 0; x < 256; x++) {
				u16 w;
				if (y >= 256) {
					// 空。上ほど濃い青、地平線に近いほど白っぽい 
					u32 r = y - 256;
					w = (u16)(((0x50 + r * 0x70 / 256) << 8) | (0xb << 4) | (0x6 - (r >> 6)));
				}
				else {
					bool odd = (((x >> 5) ^ (y >> 5)) & 1) != 0;
					u32 yy = odd ? 0x90 : 0x50;
					u32 uu = odd ? 0x6 : 0x5;
					u32 vv = odd ? 0x5 : 0x6;
					// 道。中央の帯と、32行ごとの白い破線 
					if ((x >= 104) && (x < 152)) {
						yy = 0x58;
						uu = 8;
						vv = 8;
						if ((x >= 124) && (x < 132) && (((y >> 4) & 1) == 0)) {
							yy = 0xe0;
						}
					}
					if (((x >= 100) && (x < 104)) || ((x >= 152) && (x < 156))) {
						yy = 0xe0;
						uu = 8;
						vv = 8;
					}
					w = (u16)((yy << 8) | (uu << 4) | vv);
				}
				mBus->write(1, (y << 8) | x, w);
			}
		}

		// マイクロプログラム。スロット0-7=Aバンク、面0、回転、CGオフセット0 
		u16 mp[16];
		for (s32 i = 0; i < 16; i++) {
			mp[i] = 0x100;	// NOP
		}
		for (u16 j = 0; j < 8; j++) {
			mp[j] = 0x20;
		}
		mReg->writeRegL(C6272_REG_BG_MPAR, 0);
		for (s32 i = 0; i < 16; i++) {
			mReg->writeRegL(C6272_REG_BG_MPDR, mp[i]);
			mBg->onWriteMicroData(mp[i]);
		}
		mReg->writeRegL(C6272_REG_BG_MPCR, C6272_BG_MPCR_MPSW);

		mReg->setReg(C6272_REG_KRAM_PAGE, C6272_KRAM_PAGE_BGP);
		mReg->writeRegL(C6272_REG_BG_MODE, 4);
		mReg->writeRegL(C6272_REG_BG_PRI, (u16)(1 | C6272_BG_PRI_RSW));
		mReg->writeRegL(C6272_REG_BG_CG0, 0);
		mReg->writeRegL(C6272_REG_BG_SCG0, 0);
		mReg->writeRegL(C6272_REG_BG_SSCR, 1);
		mReg->writeRegL(C6272_REG_BG_SIZE0, 0x8989);	// 副画面 256x512、主画面 256x512 
		sTestLine = 0;
		sTestFrame = 0;
	}
#endif

#if C62EMU_KING_RAINBOW_TEST == 1
	// RAINBOW のテスト。rpic をKRAMのページ1の先頭に置き、KRで転送する。
	//   rpic: 16バイトのヘッダー + 圧縮データ。DCT(24bpp)は上位バイトが先、RLEは下位バイトが先のワード 
	//   TSR=8、ブロック数は rpic のヘッダー。240ライン(15ブロック)なら 22 ラスター目から表示される 
	//   HuC6271 のレジスタは Machine::reset で設定する 
	{
		FILE *fp = fopen(C62EMU_KING_RAINBOW_FILE, "rb");
		if (fp) {
			static u8 rpic[0x20000 * 2];
			size_t size = fread(rpic, 1, sizeof(rpic), fp);
			fclose(fp);

			if (size > 16) {
				bool rle = (rpic[1] <= 8);
				u32 blocks = rpic[8];
				u32 words = (u32)(size - 16) / 2;
				for (u32 i = 0; i < words; i++) {
					const u8 *d = &rpic[16 + i * 2];
					u16 w = rle ? (u16)(d[0] | (d[1] << 8)) : (u16)((d[0] << 8) | d[1]);
					mBus->write(1, i, w);
				}

				// KR。転送ページは 1（HuC6230 が 0、BG は使わない）
				mReg->setReg(C6272_REG_KRAM_PAGE, mReg->getReg(C6272_REG_KRAM_PAGE) | C6272_KRAM_PAGE_RAP);
				mReg->setReg(C6272_REG_KR_TSA, 0);
				mReg->setReg(C6272_REG_KR_TSR, 8);
				mReg->setReg(C6272_REG_KR_LEN, blocks);
				mReg->setReg(C6272_REG_KR_CR, C6272_KR_CR_REN);
				printf("c6272::Core::reset: rainbow %s words=%u blocks=%u rle=%d\n",
					C62EMU_KING_RAINBOW_FILE, words, blocks, rle ? 1 : 0);
			}
		}
		else {
			printf("not found rpic.\n");
		}
	}
#endif
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: ドットクロック 
// Param	: サイクル数 
// Retuen	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onDotClock(u32 cycles)
{
	mDot += cycles;
	while (mDot >= C62EMU_CLOCK_DCLK_256) {
		mDot -= C62EMU_CLOCK_DCLK_256;

		// BG面処理部（表示期間。K-BUS最優先なので調停なしで先に処理する）
		mBg->onDotClock(C62EMU_CLOCK_DCLK_256);

		// 水平カウンタを更新 
		u16 raster = mReg->readRegL(C6272_REG_RASTER_COUNT) + 1;
		mReg->writeRegL(C6272_REG_RASTER_COUNT, raster);

		// 水平割り込み 
		if (raster >= 262) {
			u16 cr = mReg->readRegL(C6272_REG_KR_CR);
			if (cr & C6272_KR_CR_RINT) {
				mReg->SET_SR_STAT_IRQ_RASTER();
			}
		}
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onHsync()
{
#if C62EMU_KING_BG_TEST == 2
	// 次のラスターの係数（H レジスタは、この onHsync で A 側に取り込まれる）
	TestMode7Line(mReg, sTestLine + 1);
	sTestLine++;
#endif
	mBg->onHsync();

	// K-BUS調停（KS/KR）。表示期間のBGが済んだあと、帰線期間に1ラスター分を割り当てる。
	// KSの転送間隔（2H/4H/8H/16H）はHSYNC単位なので、ここで1回刻む 
	mBus->process();
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onVsync()
{
#if C62EMU_KING_BG_TEST == 2
	sTestLine = 0;
	sTestFrame++;
#endif

#if C62EMU_KING_RAINBOW_TEST == 1
	static s32 rainY = 0;
	rainY = (rainY + 1) & 63;
	mReg->setReg(C6272_REG_KR_TSR, 8+rainY);
#endif
	mBg->onVsync();

	// ラスターカウンタは VSYNC で戻る（KR の転送開始位置、REG.44 の読み出しの基準）
	mReg->writeRegL(C6272_REG_RASTER_COUNT, 0);
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータをVCEに流す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::kickVideo()
{
	if (mRasterizer) {
		mRasterizer->dispatch();
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// UpdateIrq
// Desc		: 割り込み出力を決め直す。SR の割り込みステータスのどれかが立っていれば出す。
//			: 変わったときだけ要求線に伝える。ステータスは K-BUS、SCSI、ラスターなどが変えるので、
//			: Core の入口（レジスタアクセス、ドットクロック、HSYNC、リセット）の最後で呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::UpdateIrq()
{
	bool active = ((mReg->readStatusReg() & C6272_SR_STAT_IRQ_ALL) != 0);
	if (active != mIrqOut) {
		mIrqOut = active;
		if (mIrq) {
			mIrq->setIrq(active);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// WriteRegL
// Desc		: レジスタ書き込み（下位） 
// Param	: 書き込むデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteRegL(u16 data)
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;
	mReg->writeRegL(ar, data);

	// SCSI 
	if (IsScsiReg(ar)) {
		mBus->writeScsiRegL(ar, data);
	}

	// BG マイクロプログラムデータ 
	if (ar == C6272_REG_BG_MPDR) {
		mBg->onWriteMicroData(data);
	}

	// WriteKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 awr = mReg->getReg(C6272_REG_KRAM_AWR);

		// 書き込み 
		mBus->write((awr >> 31) & 0x1, awr & 0x3ffff, data);

		// 更新 
		s32 offset = ((s32)((awr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(awr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_AWR, (u32)((awr & ~0x1ffff) | kaddr));
	}
}
//--------------------------------------------------------------------------------------------------
// WriteRegH
// Desc		: レジスタ書き込み（上位） 
// Param	: 書き込むデータ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteRegH(u16 data)
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;
	mReg->writeRegH(ar, data);

	// SCSI 
	if (IsScsiReg(ar)) {
		mBus->writeScsiRegH(ar, data);
	}

	// WriteKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 awr = mReg->getReg(C6272_REG_KRAM_AWR);

		// 書き込み 
		mBus->write((awr >> 31) & 0x1, awr & 0x3ffff, data);

		// 更新 
		s32 offset = ((s32)((awr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(awr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_AWR, (u32)((awr & ~0x1ffff) | kaddr));
	}
}
//--------------------------------------------------------------------------------------------------
// ReadRegL
// Desc		: レジスタ読み出し（下位） 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadRegL()
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;

	// SCSI（読み出しと書き込みで意味が違うので、Scsi が持つ値を返す）
	if (IsScsiReg(ar)) {
		return (mBus->readScsiRegL(ar));
	}

	// 読むと割り込みステータスがクリアされるレジスタ 
	if (ar == C6272_REG_SCSI_SUBDATA) {
		mReg->CLR_SR_STAT_IRQ_SBCODE();
	}
	else if (ar == C6272_REG_KS_STAT) {
		mReg->CLR_SR_STAT_IRQ_SOUND();
	}

	// ReadKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 arr = mReg->getReg(C6272_REG_KRAM_ARR);

		// 書き込み 
		u16 kdata = mBus->read((arr >> 31) & 0x1, arr & 0x3ffff);
		mReg->writeRegL(ar, kdata);

		// 更新 
		s32 offset = ((s32)((arr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(arr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_ARR, (u32)((arr & ~0x1ffff) | kaddr));
	}

	return (mReg->readRegL(ar));
}
//--------------------------------------------------------------------------------------------------
// ReadRegH
// Desc		: レジスタ読み出し（上位） 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadRegH()
{
	u8 ar = mReg->readStatusReg() & C6272_SR_MASK_AR;

	// SCSI 
	if (IsScsiReg(ar)) {
		return (mBus->readScsiRegH(ar));
	}

	// ReadKRAM（L/H 関係なくKRAMにアクセスする）
	if (ar == C6272_REG_KRAM_DATA) {
		u32 arr = mReg->getReg(C6272_REG_KRAM_ARR);

		// 書き込み 
		u16 kdata = mBus->read((arr >> 31) & 0x1, arr & 0x3ffff);
		mReg->writeRegH(ar, kdata);

		// 更新 
		s32 offset = ((s32)((arr >> 18) & 0x3ff) << 22) >> 22;
		s32 kaddr = (s32)(arr & 0x1ffff);
		kaddr += offset;
		kaddr &= 0x1ffff;
		mReg->setReg(C6272_REG_KRAM_ARR, (u32)((arr & ~0x1ffff) | kaddr));
	}
	
	return (mReg->readRegH(ar));
}

}	// c6272
}	// c62emu
	
