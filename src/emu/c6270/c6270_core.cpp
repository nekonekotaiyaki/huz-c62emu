//--------------------------------------------------------------------------------------------------
// File		: c6270_core.cpp
// Desc		: 7UP コア 
//--------------------------------------------------------------------------------------------------
#include "c6270_core.h"
#include <stdio.h>

// タイミングレジスタのフィールド 
#define	HSR_HSW(r)			((r) & 0x1f)
#define	HSR_HDS(r)			(((r) >> 8) & 0x7f)
#define	HDR_HDW(r)			((r) & 0x7f)
#define	HDR_HDE(r)			(((r) >> 8) & 0x7f)
#define	VPR_VSW(r)			((r) & 0x1f)
#define	VPR_VDS(r)			(((r) >> 8) & 0xff)
#define	VDW(r)				((r) & 0x1ff)
#define	VCR(r)				((r) & 0xff)

// 1ラインのドット数(8ドット単位) 
#define	LINE_DOTS(hsr, hdr) \
	((HSR_HSW(hsr) + 1 + HSR_HDS(hsr) + 1 + \
	  HDR_HDW(hdr) + 1 + HDR_HDE(hdr) + 1) * 8)

// 垂直の各区間のライン数 
#define	V_SYNC_LINES(vsw)	((vsw) + 1)
#define	V_TOP_LINES(vds)	((vds) + 2)
#define	V_ACTIVE_LINES(vdw)	((vdw) + 1)
#define	V_BOTTOM_LINES(vcr)	(vcr)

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

	mReg = new Register();
	mBus = new Bus();
	mRaster = 0;
	mVdw = 0;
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

	mRaster = 0;
	mVdw = 0;
	mIsBurst = false;

	// test
	mReg->setReg(C6270_REG_CR, 0xc5);
	mReg->setReg(C6270_REG_RCR, 0x1f);
	mReg->setReg(C6270_REG_BXR, 0x0);
	mReg->setReg(C6270_REG_BYR, 0x0);
	mReg->setReg(C6270_REG_MWR, 0x7 << 4);
	mReg->setReg(C6270_REG_DCR, 0xf);
	mReg->setReg(C6270_REG_VPR, 0x1102);
	mReg->setReg(C6270_REG_VDR, 0x00ef);
	mReg->setReg(C6270_REG_VCR, 0x0002);
	//mReg->setReg(C6270_REG_HSR, 0x0202);
	//mReg->setReg(C6270_REG_HDR, 0x041f);
	mReg->setReg(C6270_REG_HSR, 0x0303);
	mReg->setReg(C6270_REG_HDR, 0x042a);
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
	mDot += cycles;
	while (mDot >= lineDots) {
		mDot -= lineDots;
		OnRaster(lineDots, cycles);
	}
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
// private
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
	// 読み込む 
	u16 vaddr = mReg->getReg(C6270_REG_MARR);
	u16 vdata = mBus->readRAM(vaddr);

	// 読み込んだデータをレジスタにセット 
	mReg->setReg(C6270_REG_VRR, vdata);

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
	// 書き込む 
	u16 vaddr = mReg->getReg(C6270_REG_MAWR);
	u16 vdata = mReg->getReg(C6270_REG_VWR);
	mBus->writeRAM(vaddr, vdata);

	// アドレスをオフセットしてレジスタにセット 
	u16 IW = (mReg->getReg(C6270_REG_CR) & C6270_CR_MASK_IW) >> 11;
	vaddr += (IW == 0) ? 1 : (32 << (IW - 1));
	mReg->setReg(C6270_REG_MAWR, vaddr);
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
	// ラスタタイミングでラッチするレジスタ 
	// BXR 次のラスタラインから有効 
	// BYR 次のラスタラインからBYR+1として有効 
	// MWR bit7=CM は次のラスタから有効 
	// HSR bit0-4=HDS, bit=8-14=HSW は各々の動作のタイミングで有効 
	// HDR bit0-6=HDW, bit=8-14=HDE は各々の動作のタイミングで有効 
	
	// 表示開始の1ラスタ前に64がセットされる 
	// ラスタタイミングでRCRと一致すると割り込みが発生する 

	u16 vpr = mReg->getReg(C6270_REG_VPR);
	s32 activeStart = V_SYNC_LINES(VPR_VSW(vpr)) + V_TOP_LINES(VPR_VDS(vpr));
	s32 activeEnd = activeStart + V_ACTIVE_LINES(mVdw);
	s32 frameEnd = activeEnd + V_BOTTOM_LINES(VCR(mReg->getReg(C6270_REG_VCR)));

	// 動く 
	mRaster++;

	// 表示区間。最初のラインがRCRの64に当たる  
	if ((mRaster >= activeStart) && (mRaster < activeEnd)) {
		s32 ypos = 64 + mRaster - activeStart;
		if (ypos == mReg->getReg(C6270_REG_RCR)) {
			mReg->SET_SR_RR();
		}
		CheckSpriteStatus(ypos);
	}

	// 表示が終わった 
	if (mRaster == activeEnd) {
		mReg->SET_SR_VD();
		OnVsync();
	}

	// フレーム終わり 
	if (mRaster >= frameEnd) {
		// 確認用 
		static s32 last = -1;
		if (frameEnd != last) {
			fprintf(stderr, "c6270: frame lines=%d (%.2f video lines)\n",
				frameEnd, (double)frameEnd * lineDots / cycles);
			last = frameEnd;
		}
		mRaster = 0;

		// VDWは次のフレームで有効 
		mVdw = VDW(mReg->getReg(C6270_REG_VDR));

		// バーストモードは次のフレームで有効  
		u8 SB = mReg->getReg(C6270_REG_CR) & C6270_CR_MASK_SB;
		u8 BB = mReg->getReg(C6270_REG_CR) & C6270_CR_MASK_BB;
		mIsBurst = ((SB == 0) && (BB == 0));
	}
}
//--------------------------------------------------------------------------------------------------
// OnVsync
// Desc		: 垂直同期タイミング 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnVsync()
{
	// MWR bit0-1=VM, bit2-3=SM, bit=4-6=SCREEN は次の垂直帰線期間のはじめに有効
	// VPR bit0-4=VSW, bit0-15=VDS は各々の動作のタイミングで有効 
	// VDW 次の垂直帰線期間のはじめに有効 
	// VCR フロントポーチが始まるタイミングで有効 
	
	u16 DCR = mReg->getReg(C6270_REG_DCR);

	// VRAM-SATB間転送 
	if (mBus->isPendingDmaSATB()) {
		u16 srcAddr = mReg->getReg(C6270_REG_DDSSR);
		mBus->dmaSATB(srcAddr);
		mBus->setDmaSATBPending((DCR & C6270_DCR_MASK_DSR) != 0);
		if (DCR & C6270_DCR_MASK_DSC) {
			mReg->SET_SR_DS();
		}
	}

	// VRAM-VRAM間転送 
	if (mBus->isPendingDmaCopy()) {
		DmaCopy();
		mBus->setDmaCopyPending(false);
	}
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
	u16 len = mReg->getReg(C6270_REG_LENR) + 1;
	bool SID = (DCR & C6270_DCR_MASK_SID) == 0;
	bool DID = (DCR & C6270_DCR_MASK_DID) == 0;

	// 転送 
	mBus->dmaCopy(destAddr, srcAddr, (s32)len, DID, SID);

	// 割り込み  
	if (DCR & C6270_DCR_MASK_DVC) {
		mReg->SET_SR_DV();
	}
}
//--------------------------------------------------------------------------------------------------
// CheckSpriteStatus
// Desc		: スプライトの状況をチェックして適用する 
// Param	: 現在処理中の仮想スクリーンのy座標  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::CheckSpriteStatus(s32 ypos)
{
// OR 条件2（ヒットしたスプライトのデータを水平帰線期間中に取り込めない）は未実装。
// CAUTION: 「取り込み」は、ヒットしたスプライトのSG0?SG3をVRAMからHuC6270内へ
//          読み込むことと解釈している（推測）。
//          必要な数値: 水平帰線期間(HDS,HDE)で使えるVRAMアクセス数と、
//          スプライト1個(CGXなら2倍)の取り込みに掛かるサイクル数。
//          マニュアルに数値がないので、実機の測定が必要。
//          実装するときは、このループの中で取り込みごとに消費して、超えたらSET_SR_OR。
	u16 CR = mReg->getReg(C6270_REG_CR);

	// スプライト表示しない 
	if ((CR & C6270_CR_MASK_SB) == 0) {
		return;
	}

	// すでにスプライトの検知が終わっている 
	u16 SR = mReg->readStatusReg();
	const u16 done = C6270_SR_MASK_CR | C6270_SR_MASK_OR;
	if ((SR & done) == done) {
		return;
	}

	// 画面外のドットは見ない 
	s32 displayDots = (HDR_HDW(mReg->getReg(C6270_REG_HDR)) + 1) * 8;
	if (displayDots > SP_LINE_DOTS_MAX) {
		displayDots = SP_LINE_DOTS_MAX;
	}

	s32 count = 0;
	u8 color[32] = {0};					// 取り出したスプライトのラインドット 
	u8 line0[SP_LINE_DOTS_MAX] = {0};	// ラインバッファ 
	bool sp0OnLine = false;

	// スプライトを順番に確認する 
	for (s32 i = 0; i < 64; i++) {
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

		// 表示数をチェック。最大は16個 
		count += (cgx == 1) ? 2 : 1;
		if (count > 16) {
			mReg->SET_SR_OR();
			break;
		}

		// ビットプレーンをデコードする 
		s32 width;
		FetchSpriteLine(&color[0], &width, sat, ypos);

		// スプライトは仮想スクリーンの(32, 64)座標が左上。  
		s32 xpos = SAT_XPOS(sat) - 32;

		if (i == 0) {

			// 一個目 
			for (s32 j = 0; j < width; j++) {
				s32 x = xpos + j;

				// ラインバッファに収まり、かつ、透明でないもの 
				if ((x >= 0) && (x < displayDots) && (color[j] != 0)) {
					line0[x] = 1;
				}
			}
			sp0OnLine = true;
		}
		else {

			// 他
			for (s32 j = 0; j < width; j++) {
				s32 x = xpos + j;

				// ラインバッファに収まり、かつ、透明でないもの 
				if ((x >= 0) && (x < displayDots) && (color[j] != 0)) {

					// 不透明なドットの位置に最初のスプライトがあるかどうか 
					if (line0[x] != 0) {
						mReg->SET_SR_CR();
						break;
					}
				}

			}

		}
	}
}
//--------------------------------------------------------------------------------------------------
// FetchSpriteLine
// Desc		: スプライトのを取り出し処理中のラインをバッファに入れる 
// Param	: 出力先バッファ 
//			: スプライトの幅 
//			: SAT 
//			: 現在処理中の仮想スクリーンのy座標  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::FetchSpriteLine(u8 *buff, s32 *width, const u16 *sat, s32 ypos)
{
	u16 pat = SAT_PCODE(sat);
	u16 pc0 = pat & 0x1;
	u16 pc1 = pat & 0x2;
	u16 pc2 = pat & 0x4;
	u16 pc3 = pat & 0x8;
	u16 spno = (pat >> 1) & 0x3ff;
	u16 cgx = SAT_CGX(sat);
	u16 cgy = SAT_CGY(sat);
	s32 height = (cgy == 0) ? 16 : (cgy == 1) ? 32 : 64;

	// 幅を確定させる 
	*width = (cgx == 1) ? 32 : 16;

	// pc1が1なら右、0なら左に配置 
	// pc2,pc3の値でつなげる 
	s32 addrx = (cgy == 1) ? (pc1 & 0x1) : 0;
	s32 addry = (cgy == 1) ? pc2 : (cgy == 3) ? pc3 : 0;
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
			plane[i] = mBus->readRAM((cell + i * 16) + line);
		}

		// 2dotモードのときはPC0で選んだ面を使う 
		// C6270_MWR_SM_2DOT
		// C6270_MWR_SM_2DOT_SEQ
		if ((mSpriteMode == C6270_MWR_SM_2DOT) ||
			(mSpriteMode == C6270_MWR_SM_2DOT_SEQ)) {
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

}	// c6270
}	// c62emu

