//--------------------------------------------------------------------------------------------------
// File		: c6261_core.cpp
// Desc		: New鉄 コア 
//--------------------------------------------------------------------------------------------------
#include "c6261_core.h"
#include <stdio.h>

// CRの各種ビット 
#define	CR_MASK_DCC		(0x0003)	// 0=263p、1=262p、2=480i、3=1/2H
#define	CR_MASK_EX		(0x0004)	// 外部同期。always zero
#define	CR_MASK_DC7		(0x0008)	// 0=5MHz dclk、1=7MHz dclk
#define	CR_MASK_BG256	(0x0040)	// 0=BG 16色、1=BG 256色 
#define	CR_MASK_SP256	(0x0080)	// 1=SP 16色、1=SP 256色 
#define	CR_MASK_BG		(0x0100)	// 0=非表示、1=表示 
#define	CR_MASK_SP		(0x0200)	// 0=非表示、1=表示 
#define	CR_MASK_BMG0	(0x0400)	// 0=非表示、1=表示 
#define	CR_MASK_BMG1	(0x0800)	// 0=非表示、1=表示 
#define	CR_MASK_BMG2	(0x1000)	// 0=非表示、1=表示 
#define	CR_MASK_BMG3	(0x2000)	// 0=非表示、1=表示 
#define	CR_MASK_BG71	(0x4000)	// 0=非表示、1=表示 

namespace c62emu {
namespace c6261 {


//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: VCEコア 
//			: CPU
//			: SB PSG
//			: 7upA
//			: 7upB
//			: Aurora
//			: King 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(
	IVce *vce,
	IClock *cpu,
	IClock *psg,
	IVideoDevice *supa,
	IVideoDevice *supb,
	IVideoDevice *aur,
	IVideoDevice *king)
{
	mReg = new Register();
	mPltt = new Palette();
	mVdc = new VdcSelector(supa, supb, aur);

	// 破棄しちゃだめ 
	mKing = king;
	mCpu = cpu;
	mPsg = psg;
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
	delete mVdc;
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

	// ステータス 
	mReg->SET_SR_AR(0);
	mReg->SET_SR_RASTER(0);
	mReg->SET_SR_OE(0);
	mReg->SET_SR_DISP(0);

	// test
	mReg->setReg(C6261_REG_CR, 0x4003);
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

	// vsync後適用のレジスタをラッチ 
	mVce->latchScreen(CR, oddEven);

	if (dcc & 0x2) {
		Interlace(dcc == 3);
	}
	else {
		NonInterlace(dcc == 0);
	}

	// 画面表示 
	mVce->output();
}
//--------------------------------------------------------------------------------------------------
// Interlace
// Desc		: インターレース 
// Param	: 1/2ドットシフトするかどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::Interlace(bool shift1by2)
{
	// NTSC信号の525ラインで回す 
	u16 oddeven = (mReg->readStatusReg() >> 14) & 0x1;
	s32 line = 0;
	for (s32 raster = 0; raster < 525; raster++) {

		if ((raster & 0x1) != oddeven) {
			continue;
		}

		// 表示状態にする 
		mReg->SET_SR_DISP(1);

		// CPUサイクルをラスター期間分進ませる 
		// Hブランク=1131クロック（この間DIPS=1）
		//mCpu->runCycles(1131);
		
		// ビデオデバイスの処理 
		mVdc->process();
		mKing->process();

		// 水平同期  
		mVdc->onHsync(line);
		mKing->onHsync(line);

		// 非表示状態にする 
		mReg->SET_SR_DISP(0);
		
		// CPUサイクルを水平同期期間分進ませる 
		// Hブランク=234クロック 
		//mCpu->runCycles(234);
		
		// PSGは本来ビデオタイミングと無関係な7.16MHz独立クロック駆動だが、 
		// エミュレータの都合上、進める場所としてここ（hsync、1ラインに1回）を使う。 
		// 1ライン=約63.556us、7.16MHzで約455クロック 
		if (mPsg) {
			mPsg->onClock(455);
		}

		// IVceに現状のレジスタを渡しておく 
		if ((line >= 22) && (line <= 261)) {
			mVce->latchRaster(line-22, mReg->get(), mPltt->get());
		}

		// ラインを更新 
		line++;
	}

	// 偶数奇数変更 
	oddeven ^= 1;
	mReg->SET_SR_OE(oddeven);

	// 垂直同期を送る 
	mVdc->onVsync();
	mKing->onVsync();

	// 非表示状態にする 
	mReg->SET_SR_DISP(0);

	// CPUサイクルを水平同期期間分進ませる 
	// Vブランク=12285クロック（9H分）
	//mCpu->runCycles(12285);
}
//--------------------------------------------------------------------------------------------------
// NonInterlace
// Desc		: ノンインターレース 
// Param	: 263ラインかどうか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::NonInterlace(bool line263)
{
	s32 numLines = line263 ? 263 : 262;
	for (s32 raster = 0; raster < numLines; raster++) {

		// 表示状態にする 
		mReg->SET_SR_DISP(1);

		// CPUサイクルをラスター期間分進ませる 
		// Hブランク=1131クロック（この間DIPS=1）
		//mCpu->runCycles(1131);
		
		// ビデオデバイスの処理 
		mVdc->process();
		mKing->process();

		// 水平同期  
		mVdc->onHsync(raster);
		mKing->onHsync(raster);

		// 非表示状態にする 
		mReg->SET_SR_DISP(0);
		
		// CPUサイクルを水平同期期間分進ませる 
		// Hブランク=234クロック 
		//mCpu->runCycles(234);
		
		// PSGは本来ビデオタイミングと無関係な7.16MHz独立クロック駆動だが、 
		// エミュレータの都合上、進める場所としてここ（hsync、1ラインに1回）を使う。 
		// 1ライン=約63.556us、7.16MHzで約455クロック 
		if (mPsg) {
			mPsg->onClock(455);
		}


		// IVceに現状のレジスタを渡しておく 
		if ((raster >= 22) && (raster <= 261)) {
			s32 line = raster - 22;
			mVce->latchRaster(line, mReg->get(), mPltt->get());
		}
	}

	// 垂直同期を送る 
	mVdc->onVsync();
	mKing->onVsync();

	// 非表示状態にする 
	mReg->SET_SR_DISP(0);

	// CPUサイクルを水平同期期間分進ませる 
	// Vブランク=12285クロック（9H分）
	//mCpu->runCycles(12285);
}

}	// c6261
}	// c62emu
	
