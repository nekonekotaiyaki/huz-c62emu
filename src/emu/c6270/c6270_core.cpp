//--------------------------------------------------------------------------------------------------
// File		: c6270_core.cpp
// Desc		: 7UP コア 
//--------------------------------------------------------------------------------------------------
#include "c6270_core.h"
#include "emu/clock_timing.h"
#include <stdio.h>
#include <string.h>

// タイミングレジスタのフィールド 
#define	HSR_HSW(r)			((r) & 0x1f)
#define	HSR_HDS(r)			(((r) >> 8) & 0x7f)
#define	HDR_HDW(r)			((r) & 0x7f)
#define	HDR_HDE(r)			(((r) >> 8) & 0x7f)
#define	VPR_VSW(r)			((r) & 0x1f)
#define	VPR_VDS(r)			(((r) >> 8) & 0xff)

// 1ラインのドット数(8ドット単位) 
#define	LINE_DOTS(hsr, hdr) \
	((HSR_HSW(hsr) + 1 + HSR_HDS(hsr) + 1 + \
	  HDR_HDW(hdr) + 1 + HDR_HDE(hdr) + 1) * 8)

// 垂直の各区間のライン数 
#define	V_SYNC_LINES(vsw)	((vsw) + 1)
#define	V_TOP_LINES(vds)	((vds) + 2)
#define	V_ACTIVE_LINES(vdw)	((vdw) + 1)
#define	V_BOTTOM_LINES(vcr)	(vcr)

// CRのEX（外部同期）。bit4,5 
#define	CR_EX(cr)			(((cr) & C6270_CR_MASK_EX) >> 4)

// SAT用マクロ 
// SAT（Sprite attribute table）は、スプライトを定義するもので、16bitを4ワードで構成される。 
// sat[0]:ypos(10bit)
// sat[1]:xpos(10bit)
// sat[2]:pcode(11bit)
// sat[3]:属性
// 属性は、bit0-bit4:カラー、bit7:SPBG、bit8:CGX、bit11:X、bit13-bit12:CGY、bit15:Y
// ypos  : y座標。デバイスの持つ仮想スクリーンでは64が原点 
// xpos  : x座標。デバイスの持つ仮想スクリーンでは32が原点 
// pcode : パターンコード。スプライト番号を指し示すもの。 
// カラー: パレットインデックス 
// SPBG  : プライオリティ。1のときスプライト表示
// CGX   : 水平方向にスプライトをつなぐフラグ。1が2個まで。pcodeのbit1で配置 
// X     : 水平反転フラグ 
// CGY   : 垂直方向にスプライトをつなぐ。1が2個、3が4個。2は未使用。pcodeのbit2,bit3で配置 
// Y     : 垂直反転フラグ 
#define	SAT_YPOS(sat)		((sat)[0] & 0x03ff)
#define	SAT_XPOS(sat)		((sat)[1] & 0x03ff)
#define	SAT_PCODE(sat)		((sat)[2] & 0x07ff)
#define	SAT_COLOR(sat)		(((sat)[3] >>  0) & 0x000f)
#define	SAT_SPBG(sat)		(((sat)[3] >>  7) & 0x0001)
#define	SAT_CGX(sat)		(((sat)[3] >>  8) & 0x0001)
#define	SAT_X(sat)			(((sat)[3] >> 11) & 0x0001)
#define	SAT_CGY(sat)		(((sat)[3] >> 12) & 0x0003)
#define	SAT_Y(sat)			(((sat)[3] >> 15) & 0x0001)

 
// ラインバッファのドット数 
#define	SP_LINE_DOTS_MAX	(1024)

// BGバッファエリア定義  
#define	BG_CHARS_MAX		(48)	// 必要な最小値は44（7MHzの344ドット/8+1）。8の倍数で48
#define	BG_COLOR_WORDS		(BG_CHARS_MAX >> 3)
#define	BG_HEADER			(BG_CHARS_MAX + BG_COLOR_WORDS)

namespace c62emu {
namespace c6270 {

//--------------------------------------------------------------------------------------------------
// コンストラクタ 
// Param	: ラスタライザー  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(ISupRasterizer *r)
{
	// 破棄しちゃダメ 
	mRasterizer = r;
	mIrq = nullptr;
	mIrqOut = false;

	mReg = new Register();
	mRam = new Ram();
	mBus = new Bus(mRam);
	mDot = 0;
	mDotClockCycles = 0;
	mRaster = 0;
	mIsRasterDone = false;

	// ラッチ変数は、reset() で決まる。それまでは0 
	memset(mSpriteCache, 0, sizeof(mSpriteCache));
	mBxr = 0;
	mByr = 0;
	mVdw = 0;
	mBB = 0;
	mSB = 0;
	mSpriteMode = 0;
	mVramMode = 0;
	mScreen = 0;
	mCGMode = 0;
	mIsBurst = false;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mBus;
	delete mRam;
	delete mReg;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	mBus->reset();
	mReg->setReg(C6270_REG_CR, 0);
	mReg->writeAddressReg(0);
	mReg->clearSR();
	UpdateIrq();

	mDot = 0;
	mRaster = 0;

	// ラッチ変数を初期化しておく 
	u16 CR = mReg->getReg(C6270_REG_CR);
	u16 MWR = mReg->getReg(C6270_REG_MWR);
	mSB = CR & C6270_CR_MASK_SB;
	mBB = CR & C6270_CR_MASK_BB;
	mBxr = mReg->getReg(C6270_REG_BXR);
	mByr = mReg->getReg(C6270_REG_BYR);
	mCGMode = MWR & C6270_MWR_MASK_CM;
	mVramMode = (u8)(MWR & C6270_MWR_MASK_VM);
	mSpriteMode = (u8)((MWR & C6270_MWR_MASK_SM) >> 2);
	mScreen = (u8)((MWR & C6270_MWR_MASK_SCREEN) >> 4);
	mIsBurst = ((mSB == 0) && (mBB == 0));

	// test
	//mReg->setReg(C6270_REG_CR, 0xc5);
	//mReg->setReg(C6270_REG_CR, 0x85);
	mReg->setReg(C6270_REG_CR, 0x05);	// burst
	mReg->setReg(C6270_REG_RCR, 0x1f);
	mReg->setReg(C6270_REG_BXR, 0x0);
	mReg->setReg(C6270_REG_BYR, 0x0);
	mReg->setReg(C6270_REG_MWR, 0x7 << 4);
	mReg->setReg(C6270_REG_DCR, 0xf);
	mReg->setReg(C6270_REG_VPR, 0x1102);
	mReg->setReg(C6270_REG_VDR, 0x00ef);
	mReg->setReg(C6270_REG_VCR, 0x0002);

	// 5MHz
	mReg->setReg(C6270_REG_HSR, 0x0202);
	mReg->setReg(C6270_REG_HDR, 0x041f);

	// 7MHz
	//mReg->setReg(C6270_REG_HSR, 0x0303);
	//mReg->setReg(C6270_REG_HDR, 0x042a);

	// CGデータを書き込む 
// TEST: gp2.scg をVRAMに載せる(BG確認用。確認が終わったら消す) 
#define	TEST_SCG_PATH		"gp2.scg"	// 実行時のカレントからの相対パス 
#define	TEST_SCG_HEADER		(16)
#define	TEST_CG_ADDR		(0x2000)	// CG先頭(ワードアドレス)。BAT(128x64=0x2000ワード)の直後 
#define	TEST_CG_CODE		(0x200)		// TEST_CG_ADDR / 16 
#define	TEST_BLANK_CODE		(0x600)		// 絵の後ろ。何も描かないタイル 		
#define	TEST_WRITE_VRAM(vaddr, data) \
{\
	writeAR(0, C6270_REG_MAWR);\
	writeDR(0, vaddr);\
	writeAR(0, C6270_REG_VWR);\
	writeDR(0, data);\
}
	{
		// VRAMを0フィル 
		for (s32 i = 0; i <= 0xffff; i++) {
			TEST_WRITE_VRAM(i, 0);
		}

		// ファイルから 
		FILE *fp = fopen(TEST_SCG_PATH, "rb");
		if (fp) {
			fseek(fp, TEST_SCG_HEADER, SEEK_SET);
			for (s32 i = 0; i < 0x4000; i++) {
				u16 data;
				fread(&data, 2, 1, fp);

				u16 vaddr = TEST_CG_ADDR + i;
				TEST_WRITE_VRAM(vaddr, data);
			}
			fclose(fp);
		}

		// 空タイル 
		for (s32 i = 0; i < 16; i++) {
			TEST_WRITE_VRAM((u16)((TEST_BLANK_CODE << 4) + i), 0);
		}

		// BAT
		for (s32 row = 0; row < 64; row++) {
			for (s32 col = 0; col < 128; col++) {
				u16 code = TEST_BLANK_CODE;
				if ((row < 32) && (col < 32)) {
					s32 block = (row / 16) * 2 + (col / 16);
					code = (u16)(TEST_CG_CODE + block * 256 + (row % 16) * 16 + (col % 16));
				}
				TEST_WRITE_VRAM((u16)(row * 128 + col), code);
			}
		}
	}
	{
#define	TEST_SSG_PATH		"sp_00.ssg"	// 実行時のカレントからの相対パス 
#define	TEST_SSG_HEADER		(16)
#define	TEST_SG_ADDR		(0x8000)	// SG先頭(ワードアドレス) 
#define	TEST_SG_CODE		(0x200)		// TEST_SG_ADDR / 64。パターン番号の基準 
#define	TEST_SAT_ADDR		(0x7f00)	// SAT先頭(ワードアドレス)。64個 x 4ワード 
#define	TEST_CELL(gx, gy)	((((gx) / 2) * 16) + ((gy) * 2) + ((gx) % 2))	// ssgのセル番号。列ペア順 
#define	TEST_SOLID_CELL		(64)	// 塗りつぶし用。SGの後ろに置く(0x9000) 
		
		// SGを載せる。16x16のセル64個 x 64ワード 
		FILE *fp = fopen(TEST_SSG_PATH, "rb");
		if (fp) {
			fseek(fp, TEST_SSG_HEADER, SEEK_SET);
			for (s32 i = 0; i < 0x1000; i++) {
				u16 data = 0;
				fread(&data, 2, 1, fp);
				TEST_WRITE_VRAM((u16)(TEST_SG_ADDR + i), data);
			}
			fclose(fp);
		}
		// 塗りつぶしセル。全ビットを1にして、すべてのドットを色15にする 
		for (s32 i = 0; i < 64; i++) {
			TEST_WRITE_VRAM((u16)(TEST_SG_ADDR + (TEST_SOLID_CELL * 64) + i), 0xffff);
		}

		// SAT。xとyは、SATの値（画面の左上が、x=32、y=64）。 
		// 車のセルは、画像の直し後の位置に合わせる（CGX=1は偶数列から）。ここは、列2、行6 
		struct TESTSPRITE {
			u16 x;
			u16 y;
			u16 cell;
			u16 cgx;
			u16 cgy;
			u16 xflip;
			u16 yflip;
		};
		static const TESTSPRITE sprites[] = {
			// x,        y,         cell,           cgx, cgy, xflip, yflip 
			//{32,         64,        TEST_CELL(0,0), 0,   0,   0,     0},	// 0: 戦闘機。左上の隅（コリジョンの基準） 
			{32,         64,        TEST_SOLID_CELL, 0,   0,   0,     0},	// 0: 戦闘機。左上の隅（コリジョンの基準） 
			{28,         64 + 48,   TEST_CELL(0,0), 0,   0,   0,     0},	// 1: 戦闘機。左に4ドットはみ出す（絵の左端が欠ける） 
			{32 + 48,    60,        TEST_CELL(0,0), 0,   0,   0,     0},	// 2: 戦闘機。上に4ラインはみ出す（絵の上端が欠ける） 
			{32 + 96,    64 + 16,   TEST_CELL(3,0), 0,   1,   0,     0},	// 3: 剣 16x32 
			{32 + 120,   64 + 16,   TEST_CELL(3,0), 0,   1,   1,     0},	// 4: 剣 水平反転（左右対称なので見た目は同じ） 
			{32 + 144,   64 + 16,   TEST_CELL(3,0), 0,   1,   0,     1},	// 5: 剣 垂直反転 
			{32 + 176,   64,        TEST_CELL(4,0), 0,   3,   0,     0},	// 6: 釣り竿 16x64 
			{256,        240 + 64 - 16, TEST_CELL(0,0), 1, 0,  0,     0},	// 7: 車 32x16。右下の隅 
			{32 + 48,    64 + 48,   TEST_CELL(0,0), 0,   0,   1,     0},	// 8: 戦闘機 水平反転 
			{32 + 192,   64,        TEST_CELL(4,0), 0,   3,   1,     0},	// 9: 釣り竿 水平反転 
			// 端のクリップ。塗りつぶしセルで、1ドットだけ掛ける 
			{32 + 252,   64 + 96,   TEST_SOLID_CELL, 0, 0, 0, 0},	// 10: 右端。画面x=252?255 の4列が出る
			{32 + 256,   64 + 120,  TEST_SOLID_CELL, 0, 0, 0, 0},	// 11: 右の外。何も出ない 
			{32 + 96,    64 + 236,  TEST_SOLID_CELL, 0, 0, 0, 0},	// 12: 下端。画面y=236?239 の4行が出る
			{32 + 120,   64 + 240,  TEST_SOLID_CELL, 0, 0, 0, 0},	// 13: 下の外。何も出ない 
			{32 - 15,    64 + 120,  TEST_SOLID_CELL, 0, 0, 0, 0},	// 14: 左端。画面x=0 に1列だけ出る 
			{32 - 16,    64 + 144,  TEST_SOLID_CELL, 0, 0, 0, 0},	// 15: 左の外。何も出ない 
			{32 + 144,   64 - 15,   TEST_SOLID_CELL, 0, 0, 0, 0},	// 16: 上端。画面y=0 に1行だけ出る 
			{32 + 168,   64 - 16,   TEST_SOLID_CELL, 0, 0, 0, 0},	// 17: 上の外。何も出ない
			{32 + 100,   64 + 150,  TEST_SOLID_CELL, 0, 0, 0, 0},	// 18: 中央。16x16 の塗りつぶしが丸ごと出る			
			{32 + 316,   64 + 60,   TEST_SOLID_CELL, 0, 0, 0, 0},	// 19: 7MHzの右端。画面x=319 に1列だけ出る 
			{32 + 320,   64 + 80,   TEST_SOLID_CELL, 0, 0, 0, 0},	// 20: 7MHzの右の外（VCEの取り込み範囲外）。何も出ない
			{32 + 340,   64 + 48,   TEST_SOLID_CELL, 0, 0, 0, 0},	// 21: 相手。画面x=340?355。344以降は6270の表示範囲外
		};
		const s32 spriteNum = sizeof(sprites) / sizeof(sprites[0]);
		for (s32 i = 0; i < 64; i++) {
			u16 word[4] = {0, 0, 0, 0};		// 使わないものは、y=0（画面の外） 
			if (i < spriteNum) {
				const TESTSPRITE *sp = &sprites[i];
				word[0] = sp->y;
				word[1] = sp->x;
				word[2] = (u16)((TEST_SG_CODE + sp->cell) << 1);
				// COLOR=0（パレット32-47）、SPBG=1（スプライト） 
				word[3] = (u16)((1 << 7) | (sp->cgx << 8) | (sp->xflip << 11) | (sp->cgy << 12) | (sp->yflip << 15));
			}
			for (s32 j = 0; j < 4; j++) {
				TEST_WRITE_VRAM((u16)(TEST_SAT_ADDR + (i * 4) + j), word[j]);
			}
		}
 
		// VRAM-SATB転送を起動する。DCRのDSRは立っていないので、1回だけ 
		writeAR(0, C6270_REG_DDSSR);
		writeDR(0, TEST_SAT_ADDR);

		mReg->setReg(C6270_REG_DCR, 0x10);	// DSR=1。SATBを毎フレーム転送する
	}		
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: ドットクロック 
// Param	: サイクル数 
// Retuen	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onDotClock(u32 cycles)
{
	// 1ラインのドット数が、レジスタ(HSR,HDR)で決まる。 
	// 最小でも (1+1+1+1)*8 = 32 ドットなので、ループは必ず終わる。 
	u32 lineDots = LINE_DOTS(mReg->getReg(C6270_REG_HSR), mReg->getReg(C6270_REG_HDR));
	mDotClockCycles = cycles;
	mDot += cycles;
	mIsRasterDone = false;
	while (mDot >= lineDots) {
		mDot -= lineDots;
		OnRaster(lineDots, cycles);
		mIsRasterDone = true;
	}
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期（外部入力）。VCEから、表示期間が終わったラインごとに呼ばれる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onHsync()
{
	// CAUTION: HSYNC/VSYNCの入出力は、CRのEXで決まる。
	//   00 : VSYNC、HSYNCは入力。外部（VCE）の信号に同期する。このエミュレータが扱うのはこれだけ。
	//   01 : VSYNCは入力。HSYNCは、マニュアルの画像が途切れていて不明。
	//   10 : 使用できません（マニュアル）。
	//   11 : VSYNC、HSYNCは出力。7UP自身が同期を作る。
	// マニュアルに「本システムにおいては00以外の設定はしないでください」とあり、
	// 00以外のときの実機の挙動は不明。水平同期は、00のときだけ受け取る 
	if (CR_EX(mReg->getReg(C6270_REG_CR)) != 0) {
		return;
	}
 
	// 水平同期で、7UPのラインの区切りと、ドットの位相を合わせる。
	// mDotは、ドットクロックを刻めないエミュレータで、クロック数を数える変数。
	// 同期でクロック数が合わせられるなら、それはmDotのクリアと同じ。
	// 5MHzのライブラリ値だと、7UPの1ライン(344ドット)がVCEの1ライン(341ドット)より長い。
	// 同期がなければ、ラインが3ドットずつ遅れて、1フレームで1ライン足りなくなる（実測済み）。
	// 7MHzでは逆に、7UP(448ドット)がVCE(455ドット)より短く、
	// 約64ラインに1回、余計に進む（計算上。未確認）。
	// CAUTION: 実機が水平同期で7UPの水平カウンタを戻すのかは、マニュアルで未確認の推測 
 
	// このVCEラインの間にラスターが処理されていなければ、ラインを打ち切って処理する 
	if (!mIsRasterDone) {
		u32 lineDots = LINE_DOTS(mReg->getReg(C6270_REG_HSR), mReg->getReg(C6270_REG_HDR));
		OnRaster(lineDots, mDotClockCycles);
	}
 
	// 次のラインは、同期から数え直す 
	mDot = 0;
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期（外部入力）。VCEから、同期パルスの先頭（ラスター0）で呼ばれる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onVsync()
{
	// CAUTION: EXについては onHsync を参照。VSYNCは、00と01のときに入力になる 
	u16 ex = CR_EX(mReg->getReg(C6270_REG_CR));
	if ((ex != 0) && (ex != 1)) {
		return;
	}
 
	// ラスターカウンターを、同期区間の先頭に合わせる。
	// フレームの順序は、バックポーチ、表示、フロントポーチ、同期。 
	// ライブラリの値(VSW=2,VDS=17,VDW=239,VCR=2)なら、先頭から3ライン後にバックポーチが始まり、
	// 22ライン後に表示が始まる。VCEの表示開始（22）と一致する。
	// OnRasterは、先にmRaster++するので、1つ手前の値を入れる 
	u16 VPR = mReg->getReg(C6270_REG_VPR);
	u16 VCR = mReg->getReg(C6270_REG_VCR) & 0xff;
	s32 activeEnd = V_TOP_LINES(VPR_VDS(VPR)) + V_ACTIVE_LINES(mVdw);
	mRaster = activeEnd + V_BOTTOM_LINES(VCR) - 1;

	// TEST: SAT0を1ドットずつ動かす 
	static s32 sx = 0;
	sx = (sx + 1) % 40;
	mBus->writeRAM(TEST_SAT_ADDR + 0, 64 + 48);			// y 
	mBus->writeRAM(TEST_SAT_ADDR + 1, 32 + 320 + sx);	// x。画面x=320?359	static s32 sx = 0;
	/*
	sx = (sx + 1) % 50;
	mBus->writeRAM(TEST_SAT_ADDR + 0, 64 + 48);	// y 
	mBus->writeRAM(TEST_SAT_ADDR + 1, 60 + sx);	// x	
	*/
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータ転送 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::kickVideo()
{
	mRasterizer->dispatch();
}
//--------------------------------------------------------------------------------------------------
// readSR
// Desc		: SR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 Core::readSR(u32 part)
{
	if (part != 0) {
		return (0);
	}

	// 読むと、割り込み要因のフラグがクリアされる。割り込み出力も下がる 
	u16 sr = mReg->readStatusReg();
	mReg->CLR_SR_FLAGS();
	UpdateIrq();
	return (sr);
}
//--------------------------------------------------------------------------------------------------
// writeAR
// Desc		: AR書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: アドレス 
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
	return ((part == 0) ? ReadReg() : 0);
}
//--------------------------------------------------------------------------------------------------
// writeDR
// Desc		: DR書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeDR(u32 part, u16 data)
{
	if (part == 0) {
		WriteReg(data);
	}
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
	mIrqOut = IsIrqActive();
	if (mIrq) {
		mIrq->setIrq(mIrqOut);
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// IsIrqActive
// Desc		: 割り込み出力の値を、フラグと許可から決める。フラグは許可に関係なく立ち、許可ビットは出力だけに効く。
//			: フラグ（SR）と許可の対応: CR=CC(CRのbit0)、OR=OC(bit1)、RR=RC(bit2)、VD=VC(bit3)、
//			: DS=DSC(DCRのbit0)、DV=DVC(bit1)
// Param	: なし
// Return	: 出力が有効なら true
//--------------------------------------------------------------------------------------------------
bool Core::IsIrqActive()
{
	u16 ie = mReg->getReg(C6270_REG_CR) & C6270_CR_MASK_IE;
	u16 dcr = mReg->getReg(C6270_REG_DCR);
	u16 enable = (u16)((ie & 0x07) | (((ie >> 3) & 1) << 5) | ((dcr & 0x03) << 3));
	return (((mReg->readStatusReg() & enable) & C6270_SR_MASK_FLAGS) != 0);
}
//--------------------------------------------------------------------------------------------------
// UpdateIrq
// Desc		: 割り込み出力を決め直す。フラグと許可から決まる。変わったときだけ要求線に伝える
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::UpdateIrq()
{
	bool active = IsIrqActive();
	if (active != mIrqOut) {
		mIrqOut = active;
		if (mIrq) {
			mIrq->setIrq(active);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// WriteReg
// Desc		: アドレスレジスタのレジスタに書き込む 
// Param	: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteReg(u16 data)
{
	u8 ar = mReg->readAddressReg() & 0x1f;
	mReg->setReg(ar, data);

	// 同時処理 
	switch (ar) {
	case C6270_REG_MARR:
		// CPUがVRAMをリードするときのアドレスを設定するレジスタ。  
		// 書き込まれると、VRAMからリードしてVRRにデータ書き込む。  
		// MARRをインクリメントする  
		ReadVRAM();
		break;
	case C6270_REG_VWR:
		// CPUからVRAMへ転送するデータを書き込むレジスタ。 
		// 書き込まれると、VRAMにデータを書き込む。 
		// MAWRをインクリメントする 
		WriteVRAM();
		break;
	case C6270_REG_LENR:
		if (mIsBurst) {
			DmaCopy();
		}
		else {
			mBus->setDmaCopyPending(true);
		}
		break;
	case C6270_REG_DDSSR:
		mBus->setDmaSATBPending(true);
		break;
	}

	// CR、DCR の許可ビットの変更や、DMAのフラグを、割り込み出力に反映する 
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// ReadReg
// Desc		: アドレスレジスタのレジスタを読み出す 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::ReadReg()
{
	u8 ar = mReg->readAddressReg() & 0x1f;
	u16 data = mReg->getReg(ar);
	
	// 同時処理 
	switch (ar) {
	case C6270_REG_VRR:
		// VRAMからCPUに転送するときに使う。
		// 読み込むとMARRレジスタで設定されたアドレスからデータを読み出す。 
		// 読み終わると、MARRレジスタをインクリメントする 
		ReadVRAM();
		break;
	}
	return (data);
}
//--------------------------------------------------------------------------------------------------
// ReadVRAM
// Desc		: VRAMからCPUへの読み出し  
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::ReadVRAM()
{
	// Busyかどうか 
	if (mBus->isRAMBusy()) {
		return;
	}

	// 読み込む 
	u16 vaddr = mReg->getReg(C6270_REG_MARR);
	u16 vdata = mBus->readRAM(vaddr);
	mReg->setReg(C6270_REG_VRR, vdata);
	SyncVRAMBusy();

	// アドレスをオフセットしてレジスタにセット 
	u16 IW = (mReg->getReg(C6270_REG_CR) & C6270_CR_MASK_IW) >> 11;
	vaddr += (IW == 0) ? 1 : (32 << (IW - 1));
	mReg->setReg(C6270_REG_MARR, vaddr);
}
//--------------------------------------------------------------------------------------------------
// WriteVRAM
// Desc		: CPUからVRAMへの書き込み 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::WriteVRAM()
{
	// Busyかどうか 
	if (mBus->isRAMBusy()) {
		return;
	}

	// 書き込む 
	u16 vaddr = mReg->getReg(C6270_REG_MAWR);
	u16 vdata = mReg->getReg(C6270_REG_VWR);
	mBus->writeRAM(vaddr, vdata);
	SyncVRAMBusy();

	// アドレスをオフセットしてレジスタにセット 
	u16 IW = (mReg->getReg(C6270_REG_CR) & C6270_CR_MASK_IW) >> 11;
	vaddr += (IW == 0) ? 1 : (32 << (IW - 1));
	mReg->setReg(C6270_REG_MAWR, vaddr);
}
//--------------------------------------------------------------------------------------------------
// SyncVRAMBusy
// Desc		: VRAMのステータスをステータスレジスタに反映する 
// Param	: なし 
// Return	: はし 
//--------------------------------------------------------------------------------------------------
void Core::SyncVRAMBusy()
{
	if (mBus->isRAMBusy()) {
		mReg->SET_SR_BSY();
	}
	else {
		mReg->RESET_SR_BSY();
	}
}
//--------------------------------------------------------------------------------------------------
// OnRaster
// Desc		: ラスター処理 
// Param	: ラインドット数 
//			: サイクル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnRaster(u32 lineDots, u32 cycles)
{
	// CR bit6=SB, bit7=BB 次のラスタから有効 
	// BXR 次のラスタから有効 
	// BYR 次のラスタからBYR+1として有効 
	// MWR bit7=CM は次のラスタから有効 
	
	// 表示開始の1ラスタ前に64がセットされる 
	// ラスタタイミングでRCRと一致すると割り込みが発生する 

	// 動く 
	mRaster++;

	u16 VPR = mReg->getReg(C6270_REG_VPR);
	u16 VCR = mReg->getReg(C6270_REG_VCR) & 0xff;
	s32 activeStart = V_TOP_LINES(VPR_VDS(VPR));
	s32 activeEnd = activeStart + V_ACTIVE_LINES(mVdw);
	s32 frameEnd = activeEnd + V_BOTTOM_LINES(VCR) + V_SYNC_LINES(VPR_VSW(VPR));

	// 出力ラインの基準。
	// フレームの先頭（バックポーチの始まり）から、VCEの表示開始（22）までのライン数。
	// 同期の幅(VSW+1)の分だけ手前になる。VSWを変えると、画面が上下にずれる 
	s32 screenTop = C62EMU_VIDEO_TOP_LINE - V_SYNC_LINES(VPR_VSW(VPR));

	// フレーム終わり 
	if (mRaster >= frameEnd) {

		/*
		// 確認用 
		static s32 last = -1;
		if (frameEnd != last) {
			fprintf(stderr, "c6270: frame lines=%d (%.2f video lines)\n",
				frameEnd, (double)frameEnd * lineDots / cycles);
			last = frameEnd;
		}
		*/
		mRaster = 0;
	}

	// 表示区間。最初のラインがRCRの64に当たる  
	bool isActiveRaster = (mRaster >= activeStart) && (mRaster < activeEnd);
	if (isActiveRaster) {
		s32 ypos = 64 + mRaster - activeStart;
		if (ypos == mReg->getReg(C6270_REG_RCR)) {
			mReg->SET_SR_RR();
		}
		s32 line = mRaster - screenTop;
		GenerateSpriteLine(ypos, line);
		GenerateBgLine(ypos, line);
	}

	// 表示が終わった 
	if (mRaster == (activeEnd - 1)) {
		mReg->SET_SR_VD();
		OnVblank();
	}

	// ラスター毎にラッチ 
	u16 CR = mReg->getReg(C6270_REG_CR);
	u16 MWR = mReg->getReg(C6270_REG_MWR);
	mBxr = mReg->getReg(C6270_REG_BXR);
	mByr = mReg->getReg(C6270_REG_BYR);
	mVdw = mReg->getReg(C6270_REG_VDR);
	mSB = CR & C6270_CR_MASK_SB;
	mBB = CR & C6270_CR_MASK_BB;
	mCGMode = MWR & C6270_MWR_MASK_CM;

	// VRAM状態を更新 
	u32 accessBudget = CalcCPUToVRAMAccessBudget(isActiveRaster);
	mBus->setRAMAccessBudget(accessBudget);
	SyncVRAMBusy();

	// このラスターで立ったフラグを、割り込み出力に反映する 
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// OnVblank
// Desc		: 垂直同期タイミング 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnVblank()
{
	// MWR bit0-1=VM, bit2-3=SM, bit=4-6=SCREEN は次の垂直帰線期間のはじめに有効
	//mReg->setReg(C6270_REG_BXR, (mReg->getReg(C6270_REG_BXR) + 1) & C6270_BXR_MASK);
	//mReg->setReg(C6270_REG_BYR, (mReg->getReg(C6270_REG_BYR) + 1) & C6270_BYR_MASK);	
	mReg->setReg(C6270_REG_BYR, 0x01d8);

	// DMAコントロール 
	u16 DCR = mReg->getReg(C6270_REG_DCR);

	// VRAM-SATB間転送 
	if (mBus->isPendingDmaSATB()) {
		u16 srcAddr = mReg->getReg(C6270_REG_DDSSR);
		mBus->dmaSATB(srcAddr);
		mBus->setDmaSATBPending((DCR & C6270_DCR_MASK_DSR) != 0);
		mReg->SET_SR_DS();	// フラグは常に立つ。DSCは割り込み出力だけに効く 
	}

	// VRAM-VRAM間転送 
	if (mBus->isPendingDmaCopy()) {
		DmaCopy();
		mBus->setDmaCopyPending(false);
	}

	// メモリ幅をラッチ 
	u16 MWR = mReg->getReg(C6270_REG_MWR);
	mVramMode = (u8)((MWR & C6270_MWR_MASK_VM) >> 0);
	mSpriteMode = (u8)((MWR & C6270_MWR_MASK_SM) >> 2);
	mScreen = (u8)((MWR & C6270_MWR_MASK_SCREEN) >> 4);

	// バーストモードは次のフレームで有効  
	mIsBurst = ((mSB == 0) && (mBB == 0));
}
//--------------------------------------------------------------------------------------------------
// DmaCopy
// Desc		: VRAM-VRAM間 DMAコピー 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::DmaCopy()
{
	u16 DCR = mReg->getReg(C6270_REG_DCR);
	u16 srcAddr = mReg->getReg(C6270_REG_SOUR);
	u16 destAddr = mReg->getReg(C6270_REG_DESR);
	u16 len = mReg->getReg(C6270_REG_LENR);
	bool SID = (DCR & C6270_DCR_MASK_SID) == 0;
	bool DID = (DCR & C6270_DCR_MASK_DID) == 0;

	// 転送 
	mBus->dmaCopy(destAddr, srcAddr, (s32)len+1, DID, SID);

	// フラグは常に立つ。DVCは割り込み出力だけに効く 
	mReg->SET_SR_DV();
}
//--------------------------------------------------------------------------------------------------
// GenerateSpriteLine
// Desc		: スプライトの状況をチェックして適用する 
// Param	: 現在処理中の仮想スクリーンのy座標  
//			: 出力中のライン番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::GenerateSpriteLine(s32 ypos, s32 line)
{
	// スプライト表示しない 
	// 仮想スクリーンのラスター位置の原点は64
	if (mSB == 0) {
		mRasterizer->latchSpriteLine(ypos - 64, nullptr);
		return;
	}

	s32 num = CollectSprites(ypos);

	// 衝突チェックとラインバッファ描画 
	u16 lineBuff[SP_LINE_DOTS_MAX];
	DrawSpriteLine(lineBuff, num);

	// ラスタライザに渡す  
	mRasterizer->latchSpriteLine(line, lineBuff);
}
//--------------------------------------------------------------------------------------------------
// GenerateBgLine
// Desc		: バックグランド用のライン情報を生成する 
//			: CG情報とCOLOR情報を保存する 
// Param	: 現在処理中の仮想スクリーンのy座標  
//			: 出力中のライン番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::GenerateBgLine(s32 ypos, s32 line)
{
	// 仮想スクリーンサイズ 
	static const u16 SCREEN_WIDTH[] = {32, 64, 128, 128};
	static const u16 SCREEN_HEIGHT[] = {32, 64};
	s32 width = (s32)SCREEN_WIDTH[mScreen & 0x3];
	s32 height = (s32)SCREEN_HEIGHT[(mScreen & 0x4) >> 2];

	s32 bgy = (mByr + (ypos - 64)) & C6270_BYR_MASK;
	s32 bgx = (mBxr >> 3) & (width - 1);	// キャラ単位 
	s32 row = (bgy >> 3) & (height - 1);	// キャラ単位 
	s32 scrolly = bgy & 0x7;

	// 表示幅とラインの先頭から表示始まるまで（キャラ単位）
	u16 HSR = mReg->getReg(C6270_REG_HSR);	
	u16 HDR = mReg->getReg(C6270_REG_HDR);
	s32 dispChars = HDR_HDW(HDR) + 1;

	// 表示しないときはヘッダのみ 
	s32 count = (mBB == 0) ? 0 : (dispChars + 1);
	if (count > BG_CHARS_MAX) {
		count = BG_CHARS_MAX;
	}

	// BGラインバッファ作成 
	u32 lineBuff[SP_LINE_DOTS_MAX >> 3] = {0};
	for (s32 i = 0; i < count; i++) {

		// BATはVRAMの0番地から配置する決まり 
		s32 col = (bgx + i) & (width - 1);
		u16 bat = mBus->fetchRAM((u16)((row * width) + col));

		// CGは1キャラ16ワード。 CG0(CH0,CH1)が8ワード、CG1(CH2,CH3)が8ワード。
		u16 addr = (u16)((bat & 0x0fff) << 4);
		u16 cg0 = 0;	// CH0,CH1
		u16 cg1 = 0;	// CH2,CH3

		// 4dotモードのとき、CG0かCG1かをCGモードで選択する 
		if (mVramMode == C6270_MWR_VM_4DOT) {

			if (mCGMode == 0) {
				cg0 = mBus->fetchRAM((u16)(addr + scrolly));
			}
			else {
				cg1 = mBus->fetchRAM((u16)(addr + 8 + scrolly));
			}
		}
		else {
			cg0 = mBus->fetchRAM((u16)(addr + scrolly));
			cg1 = mBus->fetchRAM((u16)(addr + 8 + scrolly));
		}

		// CG領域に書き込み 
		lineBuff[i] = (u32)cg0 | ((u32)cg1 << 16);

		// COLOR領域に書き込み 
		// 4bitずつBATのカラーを保存する 
		s32 index = BG_CHARS_MAX + (i >> 3);
		u32 colorwords = ((u32)(bat >> 12) << ((i & 7) * 4));
		lineBuff[index] |= colorwords;
	}

	// ヘッダ。
	// bit0-bit2:スクロール端数（BXR&7)
	// bit8-bit15:表示幅（キャラ単位） 
	// bit16:7MHzのドットクロックかどうか。VCEが取り込むドット数が、5MHzで256、7MHzで320になる 
	// // ラスタライザは、7UPの表示開始から、この数のドットを取り込む。
	// CAUTION: VCEの取り込み開始位置は、マニュアルに記述がない。7UPの表示開始と仮定している。
	//   HDS、HDEは仮想スクリーンのレジスタとして扱い、画面上の位置には効かせていない 
	u32 dc7 = (mDotClockCycles == C62EMU_CLOCK_DCLK_320) ? 1 : 0;
	lineBuff[BG_HEADER] = (u32)((mBxr & 0x7) | (dispChars << 8) | (dc7 << 16));

	// ラッチ 
	mRasterizer->latchBgLine(line, lineBuff);	
}
//--------------------------------------------------------------------------------------------------
// FetchSprite
// Desc		: スプライトのを取り出し処理中のラインをバッファに入れる 
// Param	: 出力先バッファ 
//			: スプライトの幅 
//			: SAT 
//			: 現在処理中の仮想スクリーンのy座標  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::FetchSprite(u8 *buff, s32 *width, const u16 *sat, s32 ypos)
{
	u16 pat = SAT_PCODE(sat);
	u16 pc0 = pat & 0x1;
	u16 pc1 = (pat >> 1) & 0x1;
	u16 pc2 = (pat >> 2) & 0x1;
	u16 pc3 = (pat >> 3) & 0x1;
	u16 spno = (pat >> 1) & 0x3ff;
	u16 cgx = SAT_CGX(sat);
	u16 cgy = SAT_CGY(sat);
	s32 height = (cgy == 0) ? 16 : (cgy == 1) ? 32 : 64;

	// 幅を確定させる 
	*width = (cgx == 1) ? 32 : 16;

	// pc1が1なら右、0なら左に配置 
	// pc2,pc3の値でつなげる 
	s32 addrx = (cgx == 1) ? pc1 : 0;
	s32 addry = (cgy == 1) ? pc2 : (cgy == 3) ? ((pc3 << 1) | pc2) : 0;
	spno = spno - addrx - addry * 2;

	// 現在のラスターがスプライトのどこかを割り出す 
	s32 row = ypos - SAT_YPOS(sat);
	if (SAT_Y(sat)) {
		row = (height - 1) - row;
	}
	s32 celly = row / 16;	// 上から何段目のセルか 
	s32 line = row % 16;	// セルの中の何ライン目か 

	// 左のセルから順にデコード 
	for (s32 cellx = 0; cellx < *width / 16; cellx++) {
		u16 cell = (spno + cellx + celly * 2) << 6;	// VRAMアドレス 

		// ビットプレーンを取り出す 
		u16 plane[4];
		for (s32 i = 0; i < 4; i++) {
			plane[i] = mBus->fetchRAM((cell + i * 16) + line);
		}

		// SM=01bモードのときはPC0で選んだ面を使う 
		if (mSpriteMode == C6270_MWR_SM_2DOT) {
			s32 first = pc0 ? 2 : 0;
			plane[0] = plane[first];
			plane[1] = plane[first + 1];
			plane[2] = 0;
			plane[3] = 0;
		}

		// ワードは左から1bitの画像。つまり、bit15が左上 
		for (s32 i = 0; i < 16; i++) {
			s32 bitpos = 15 - i;
			buff[cellx * 16 + i] = (((plane[0] >> bitpos) & 1) << 0)
								  | (((plane[1] >> bitpos) & 1) << 1)
								  | (((plane[2] >> bitpos) & 1) << 2)
								  | (((plane[3] >> bitpos) & 1) << 3);
		}
	}

	// 水平反転の適用 
	if (SAT_X(sat)) {
		for (s32 i = 0; i < *width / 2; i++) {
			u8 temp = buff[i];
			buff[i] = buff[*width - 1 - i];
			buff[*width - 1 - i] = temp;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// DrawSpriteLine
// Desc		: 取り込んだスプライトをSAT順に重ねて書き出す 
// Param	: 出力先ラインバッファ 
//			: 表示するSATキャッシュのサイズ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::DrawSpriteLine(u16 *lineBuff, s32 num)
{
	// 画面外のドットは見ない 
	s32 displayDots = (HDR_HDW(mReg->getReg(C6270_REG_HDR)) + 1) * 8;
	if (displayDots > SP_LINE_DOTS_MAX) {
		displayDots = SP_LINE_DOTS_MAX;
	}

	// ラインバッファ。空は-1 
	u8 owner[SP_LINE_DOTS_MAX];
	memset(owner, 0xff, SP_LINE_DOTS_MAX);
	memset(lineBuff, 0, sizeof(u16) * SP_LINE_DOTS_MAX);

	// SAT番号順に不当目なドットを書き込む 
	// SATが表示される仮想スクリーンのX座標の原点は32
	for (s32 i = 0; i < num; i++) {
		const SPRITE *sp = &mSpriteCache[i];
		s32 xpos = SAT_XPOS(sp->sat) - 32;

		// 横方向に32dot
		for (s32 j = 0; j < 32; j++) {
			s32 x = xpos + j;

			// 範囲外あるいは透明のときは描画しない 
			if ((x < 0) || (x >= displayDots) || (sp->dots[j] == 0)) {
				continue;
			}

			// 描画する。0番のSATが優先順位が一番高い 
			// 0番と重なったら衝突割り込み発生 
			// VD8=SPBG
			// VD7-VD4=SP COLOR
			// VD0-VD3=SG0-SG3
			if (owner[x] == 0xff) {
				owner[x] = (u8)sp->index;
				lineBuff[x] = sp->dots[j];
			}
			else if (owner[x] == 0) {
				mReg->SET_SR_CR();
			}
		}
	}
}
//--------------------------------------------------------------------------------------------------
// CollectSprites
// Desc		: 表示可能なスプライトをキャッシュする 
// Param	: 現在のラスター 
// Return	: キャッシュしたSATの数 
//--------------------------------------------------------------------------------------------------
s32 Core::CollectSprites(s32 ypos)
{
	// 水平帰線期間中に、ヒットしたスプライトのSG0からSG3をVRAMから取り込む 
	// 取り込みに使えるドット数に収まらなければOR 
	// ライン単位で処理するので、ドットの進みは再現せず、合計の取り込み時間だけを数える 
	s32 fetchBudget = CalcFetchSpriteDotBudget();
	s32 fetchDots = 0;

	s32 numCells = 0;
	s32 num = 0;

	// スプライトの表示制限
	// スプライトは、同一水平ライン上に16個まで存在することができます。
	// 同一水平ライン上に17個以上のスプライトを表示しようとすると、
	// 優先順位の高い16個のスプライトが表示され、17番目以降のスプライトは表示されません。
	// スプライトは水平同期レジスタ、水平表示レジスタの設定値により表示可能数が制限されます。
	s32 searchable = SearchableSATs();
	for (s32 i = 0; i < searchable; i++) {
		const u16 *sat = mBus->readSATB(i);
		s32 cgx = SAT_CGX(sat);
		s32 cgy = SAT_CGY(sat);

		// このラインにいなければ次 
		s32 top = SAT_YPOS(sat);
		s32 height = (cgy == 0) ? 16 : (cgy == 1) ? 32 : 64;
		bool isOnLine = ((ypos >= top) && (ypos < (top + height)));
		if (!isOnLine) {
			continue;
		}

		// 表示数をチェック 
		numCells += (cgx == 1) ? 2 : 1;
		if (numCells > 16) {
			mReg->SET_SR_OR();
			break;
		}

		// 取り込み時間をチェック 
		fetchDots += FetchSpriteDots(cgx == 1);
		if (fetchDots > fetchBudget) {
			mReg->SET_SR_OR();
			break;
		}

		// 取り込む。32dotに満たない分は透明 
		SPRITE *sp = &mSpriteCache[num++];
		s32 width;
		u8 color[32];
		memset(color, 0, sizeof(color));
		FetchSprite(color, &width, sat, ypos);

		// ビデオ出力の値（VD8=SPBG、VD7-4=SP COLOR、VD3-0=SG3-SG0）
		// 色が0のときはSP COLORも0
		u16 VD = (u16)((SAT_SPBG(sat) << 8) | (SAT_COLOR(sat) << 4));
		for (s32 j = 0; j < 32; j++) {
			sp->dots[j] = (color[j] != 0) ? (u16)(VD | color[j]) : (u16)0;
		}

		// SATの番号とSATをコピーする。 
		sp->index = (u32)i;
		memcpy(sp->sat, sat, sizeof(sp->sat));
	}
	return (num);
}
//--------------------------------------------------------------------------------------------------
// SearchableSATs
// Desc		: サーチ可能なSATの数をHDW設定から求める 
// Param	: なし 
// Return	: SATの数 
//--------------------------------------------------------------------------------------------------
s32 Core::SearchableSATs()
{
	s32 d = HDR_HDW(mReg->getReg(C6270_REG_HDR)) + 1;
	if (d >= 32) {
		return (64);
	}
	return ((mSpriteMode <= C6270_MWR_SM_2DOT) ? (2 * d + 1) : (2 * d));
}
//--------------------------------------------------------------------------------------------------
// CalcFetcSpritehDotBudge
// Desc		: フェッチ可能なスプライトのドット数を求める 
// Param	: なし  
// Return	: ドット数 
//--------------------------------------------------------------------------------------------------
s32 Core::CalcFetchSpriteDotBudget()
{
	// 取り込めるスプライト数は e-2 を基準とする 
	// e = HDE+HSW+HDS+3 = 水平帰線期間のキャラクタサイクル数 
	u16 HSR = mReg->getReg(C6270_REG_HSR);
	u16 HDR = mReg->getReg(C6270_REG_HDR);
	s32 e = HDR_HDE(HDR) + HSR_HSW(HSR) + HSR_HDS(HSR) + 3;
	s32 chars = e - 2;

	if (chars < 0) {
		chars = 0;
	}

	// ドットに戻す 
	return (chars * 8);
}
//--------------------------------------------------------------------------------------------------
// FetchSpriteDots
// Desc		: フェッチできるスプライトのドット数を求める 
// Param	: 水平方向に連結するかどうか 
// Return	: ドット数 
//--------------------------------------------------------------------------------------------------
s32 Core::FetchSpriteDots(bool cgx)
{
	// SMごとのVRAMアクセス(1キャラクタサイクル=8ドット)
	// SM=00: 1ドット幅。SP0,SP1,SP2,SP3,SP0,SP1,SP2,SP3を1ワードずつ。スプライト2個分で8ドット 
	// SM=01: 2ドット幅。SP0+SP2,SP1+SP3を2ワードずつ(PC0で2面を選ぶ)。スプライト2個分で8ドット 
	// SM=10: 2ドット幅。SP0,SP1,SP2,SP3を1ワードずつ。スプライト1個分で8ドット 
	// SM=11: 4ドット幅。SP0+SP2,SP1+SP3を2ワードずつ。連続する2キャラクタサイクルで1個分(16ドット) 
	static const s32 fetchDots[4] = { 4, 4, 8, 16 };
	s32 dots = fetchDots[mSpriteMode & 3];
	return (cgx ? (dots * 2) : dots);
}
//--------------------------------------------------------------------------------------------------
// CalcCPUToVRAMAccessBudget
// Desc		: BG処理におけるキャラあたりのCPUに割り当てられる回数
// Param	: 表示するかどうか 
// Return	: CPUのアクセス回数 
//--------------------------------------------------------------------------------------------------
s32 Core::CalcCPUToVRAMAccessBudget(bool isDisplayLine)
{
	if (!isDisplayLine || mIsBurst) {
		return (0x7fffffff);
	}

	// VMのサイクル（8bit）あたりのCPUの割り当て回数 
	// VM=00: 1ドット幅。CPU,BAT,CPU,-,CPU,CG0,CPU,CG1
	// VM=01: 2ドット幅。BAT,CPU,CG0,CG1
	// VM=10: 同上  
	// VM=11: 4ドット幅。BAT,CG0 or CG1
	static const s32 cpuSlots[] = {4, 1, 1, 0};
	const s32 n = cpuSlots[mVramMode & 0x3];

	// CAUTION: 水平帰線期間は、スプライトの取り込みで使うので数えない 
	u16 HDR = mReg->getReg(C6270_REG_HDR);
	u16 width = HDR_HDW(HDR) + 1;
	return (width * n);
}

}	// c6270
}	// c62emu

