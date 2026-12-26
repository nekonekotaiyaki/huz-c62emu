//--------------------------------------------------------------------------------------------------
// File		: c6261_core.cpp
// Desc		: New鉄 コア 
//--------------------------------------------------------------------------------------------------
#include "c6261_core.h"
#include "emu/clock_timing.h"
#include <stdio.h>

// CRの各種ビット 
#define	CR_MASK_DCC					(0x0003)	// 0=263p、1=262p、2=480i、3=1/2H
#define	CR_MASK_EX					(0x0004)	// 外部同期。always zero
#define	CR_MASK_DC7					(0x0008)	// 0=5MHz dclk、1=7MHz dclk
#define	CR_MASK_BG256				(0x0040)	// 0=BG 16色、1=BG 256色 
#define	CR_MASK_SP256				(0x0080)	// 1=SP 16色、1=SP 256色 
#define	CR_MASK_BG					(0x0100)	// 0=非表示、1=表示 
#define	CR_MASK_SP					(0x0200)	// 0=非表示、1=表示 
#define	CR_MASK_BMG0				(0x0400)	// 0=非表示、1=表示 
#define	CR_MASK_BMG1				(0x0800)	// 0=非表示、1=表示 
#define	CR_MASK_BMG2				(0x1000)	// 0=非表示、1=表示 
#define	CR_MASK_BMG3				(0x2000)	// 0=非表示、1=表示 
#define	CR_MASK_BG71				(0x4000)	// 0=非表示、1=表示 

// 有効ライン 
#define	VIDEO_ACTIVE_LINE_START		(C62EMU_VIDEO_TOP_LINE)
#define	VIDEO_ACTIVE_LINE_END		(C62EMU_VIDEO_LINES + C62EMU_VIDEO_TOP_LINE)


namespace c62emu {
namespace c6261 {


//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: VCEコア 
//			: Auroraラスタライザ 
//			: CPU
//			: TMC（マスタークロックを受ける） 
//			: SB PSG
//			: 7upA
//			: 7upB
//			: Aurora
//			: King 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(
	IClock *cpu,
	IClock *tmc,
	IClock *psg,
	IVce *vce,
	IVdcSelector *vdcsel,
	IVideoDevice *supa,
	IVideoDevice *supb,
	IVideoDevice *aur,
	IVideoDevice *king)
{
	mReg = new Register();
	mPltt = new Palette();
	mVdcBusSel = new VdcBusSelector(
		supa,
		supb,
		aur,
		dynamic_cast<IAuroraSelect*>(aur),
		vdcsel);

	// 破棄しちゃだめ 
	mCpu = cpu;
	mTmc = tmc;
	mPsg = psg;
	mAurora = dynamic_cast<IClock*>(aur);
	mKing = king;
	mVce = vce;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mReg;
	delete mPltt;
	delete mVdcBusSel;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	mReg->setReg(C6261_REG_CR, 0);
	mReg->setReg(C6261_REG_CPA, 0);
	mReg->setReg(C6261_REG_CPW, 0);
	mReg->setReg(C6261_REG_CPR, 0);
	mReg->setReg(C6261_REG_CPO1, 0);
	mReg->setReg(C6261_REG_CPO2, 0);
	mReg->setReg(C6261_REG_CPO3, 0);
	mReg->setReg(C6261_REG_CPO4, 0);
	mReg->setReg(C6261_REG_PRI1, 0);
	mReg->setReg(C6261_REG_PRI2, 0);
	mReg->setReg(C6261_REG_CKY, 0);
	mReg->setReg(C6261_REG_CKU, 0);
	mReg->setReg(C6261_REG_CKV, 0);
	mReg->setReg(C6261_REG_CCR, 0);
	mReg->setReg(C6261_REG_BLE, 0);
	mReg->setReg(C6261_REG_SPBL, 0xFF);
	mReg->setReg(C6261_REG_BL1A, 0);
	mReg->setReg(C6261_REG_BL1B, 0);
	mReg->setReg(C6261_REG_BL2A, 0);
	mReg->setReg(C6261_REG_BL2B, 0);
	mReg->setReg(C6261_REG_BL3A, 0);
	mReg->setReg(C6261_REG_BL3B, 0);

	// アドレスレジスタ 
	mReg->writeAddressReg(0x00);

	// パレットRAMは0番だけクリア 
	mPltt->write(0, 0x0000);

	// ステータス 
	mReg->SET_SR_AR(0);
	mReg->SET_SR_RASTER(0);
	mReg->SET_SR_OE(0);
	mReg->SET_SR_DISP(0);

#if C62EMU_DEVICE_TEST
	TestReset();
#endif
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 更新処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::process()
{
	u16 CR = mReg->getReg(C6261_REG_CR);
	u16 oddEven = mReg->readStatusReg() & C6261_SR_MASK_OE;
	u16 dcc = CR & CR_MASK_DCC;	// 0=263p、1=262p、2=480i、3=480i halfShift
	u16 dc7 = CR & CR_MASK_DC7;

	// vsync後適用のレジスタをラッチ 
	mVce->latchScreen(CR, oddEven);

	if (dcc & 0x2) {
		Interlace((dcc == 3), (dc7 != 0));
	}
	else {
		NonInterlace((dcc == 0), (dc7 != 0));
	}

	// ビデオ出力 
	mVdcBusSel->kickVideo();
	mKing->kickVideo();

	// 画面表示 
	mVce->output();
}
//--------------------------------------------------------------------------------------------------
// readSR
// Desc		: SR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
u16 Core::readSR(u32 part)
{
	if (part != 0) {
		return (0);
	}
	return (mReg->readStatusReg());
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
	if (part != 0) {
		return;
	}
	mReg->writeAddressReg(data);
}
//--------------------------------------------------------------------------------------------------
// readDR
// Desc		: DR読み出し 
// Param	: 上位か下位か（0=Low、1=High） 
// Return	: レジスタの値 
//--------------------------------------------------------------------------------------------------
u16 Core::readDR(u32 part)
{
	if (part != 0) {
		return (0);
	}
	u16 ar = mReg->readStatusReg() & C6261_SR_MASK_AR;
	if (ar > C6261_REG_BL3B) {
		return (0);
	}
	if (ar == C6261_REG_CPR) {
		// パレットを読んで、CPA を進める（CAUTION）
		u16 cpa = mReg->getReg(C6261_REG_CPA) & 0x1ff;
		u16 v = mPltt->read(cpa);
		mReg->setReg(C6261_REG_CPA, (cpa + 1) & 0x1ff);
		return (v);
	}
	return (mReg->getReg(ar));
}
//--------------------------------------------------------------------------------------------------
// writeDR
// Desc		: DRに書き込み 
// Param	: 上位か下位か（0=Low、1=High） 
//			: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeDR(u32 part, u16 data)
{
	if (part != 0) {
		return;
	}
	u16 ar = mReg->readStatusReg() & C6261_SR_MASK_AR;
	if (ar > C6261_REG_BL3B) {
		return;
	}
	mReg->setReg(ar, data);
	if (ar == C6261_REG_CPW) {
		// パレットに書いて、CPA を進める（CAUTION）
		u16 cpa = mReg->getReg(C6261_REG_CPA) & 0x1ff;
		mPltt->write(cpa, data);
		mReg->setReg(C6261_REG_CPA, (cpa + 1) & 0x1ff);
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Interlace
// Desc		: インターレース 
// Param	: 1/2ドットシフトするかどうか 
//			: 7MHzモードかどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::Interlace(bool shift1by2, bool use7MHz)
{
	// 垂直同期（同期パルスの先頭。ラスター0）
	mVdcBusSel->onVsync();
	mKing->onVsync();

	// NTSC信号の525ラインで回す 
	u16 oddeven = (mReg->readStatusReg() >> 14) & 0x1;
	s32 line = 0;
	for (s32 raster = 0; raster < 525; raster++) {

		if ((raster & 0x1) != oddeven) {
			continue;
		}

		// ラスターカウント。CAUTION: 垂直同期の先頭のラインを 0 とした（インターレースでは、フィールドの中のライン）
		mReg->SET_SR_RASTER((u16)line);

		// 表示状態にする 
		mReg->SET_SR_DISP(1);

		// サイクルをラスター期間分進ませる 
		mCpu->onClock(C62EMU_CLOCK_CPU_H_ACTIVE);
		
		// ビデオデバイスの処理 
		mVdcBusSel->onDotClock(use7MHz ? C62EMU_CLOCK_DCLK_320 : C62EMU_CLOCK_DCLK_256);
		mKing->onDotClock(C62EMU_CLOCK_DCLK_256);

		// 非表示状態にする 
		mReg->SET_SR_DISP(0);

		// 水平同期 
		mVdcBusSel->onHsync();
		mKing->onHsync();
		
		// CPUサイクルを水平同期期間分進ませる 
		mCpu->onClock(C62EMU_CLOCK_CPU_H_BLANK);
		mPsg->onClock(C62EMU_CLOCK_PSG);
		mTmc->onClock(C62EMU_CLOCK_TMC);
		mAurora->onClock(C62EMU_CLOCK_AURORA);
		
		// IVceに現状のレジスタを渡しておく 
		if ((line >= VIDEO_ACTIVE_LINE_START) && (line < VIDEO_ACTIVE_LINE_END)) {
			mVce->latchRaster(line-VIDEO_ACTIVE_LINE_START, mReg->get(), mPltt->get());
		}

		// ラインを更新 
		line++;
	}

	// 偶数奇数変更 
	oddeven ^= 1;
	mReg->SET_SR_OE(oddeven);

	// 非表示状態にする 
	mReg->SET_SR_DISP(0);

	// CPUサイクルを水平同期期間分進ませる 
	mCpu->onClock(C62EMU_CLOCK_CPU_V_BLANK);
	mTmc->onClock(C62EMU_CLOCK_TMC_V_BLANK);
}
//--------------------------------------------------------------------------------------------------
// NonInterlace
// Desc		: ノンインターレース 
// Param	: 263ラインかどうか 
//			: 7MHzモードかどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::NonInterlace(bool line263, bool use7MHz)
{
	// 垂直同期（同期パルスの先頭。ラスター0）
	mVdcBusSel->onVsync();
	mKing->onVsync();

	// 標準的なラインで回す 
	s32 numLines = line263 ? 263 : 262;
	for (s32 raster = 0; raster < numLines; raster++) {

		// ラスターカウント。CAUTION: 垂直同期の先頭のラインを 0 とした（263ラインでは 0〜262）
		mReg->SET_SR_RASTER((u16)raster);

		// 表示状態にする 
		mReg->SET_SR_DISP(1);

		// CPUサイクルをラスター期間分進ませる 
		mCpu->onClock(C62EMU_CLOCK_CPU_H_ACTIVE);
		
		// ビデオデバイスの処理 
		mVdcBusSel->onDotClock(use7MHz ? C62EMU_CLOCK_DCLK_320 : C62EMU_CLOCK_DCLK_256);
		mKing->onDotClock(C62EMU_CLOCK_DCLK_256);

		// 非表示状態にする 
		mReg->SET_SR_DISP(0);

		// 水平同期 
		mVdcBusSel->onHsync();
		mKing->onHsync();
		
		// CPUサイクルを水平同期期間分進ませる 
		mCpu->onClock(C62EMU_CLOCK_CPU_H_BLANK);
		mPsg->onClock(C62EMU_CLOCK_PSG);
		mTmc->onClock(C62EMU_CLOCK_TMC);
		mAurora->onClock(C62EMU_CLOCK_AURORA);
		
		// IVceに現状のレジスタを渡しておく 
		if ((raster >= VIDEO_ACTIVE_LINE_START) && (raster < VIDEO_ACTIVE_LINE_END)) {
			s32 line = raster - VIDEO_ACTIVE_LINE_START;
			mVce->latchRaster(line, mReg->get(), mPltt->get());
		}
	}

	// 非表示状態にする 
	mReg->SET_SR_DISP(0);

	// CPUサイクルを水平同期期間分進ませる 
	mCpu->onClock(C62EMU_CLOCK_CPU_V_BLANK);
	mTmc->onClock(C62EMU_CLOCK_TMC_V_BLANK);
}

}	// c6261
}	// c62emu
	
