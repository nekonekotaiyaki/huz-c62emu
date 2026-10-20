//--------------------------------------------------------------------------------------------------
// File		: c6261_core.cpp
// Desc		: New鉄 コア 
//--------------------------------------------------------------------------------------------------
#include "c6261_core.h"
#include <stdio.h>

// マスタークロック 
#define	C62EMU_MCLK_H_ACTIVE		(2262)	// 42.95MHz で 1 ライン(63.556us)
#define	C62EMU_MCLK_H_BLANK			(468)
#define	C62EMU_MCLK_V_BLANK			(24570)	// 9H分 

// 各クロック 
#define	C62EMU_CLOCK_PSG			((C62EMU_MCLK_H_ACTIVE + C62EMU_MCLK_H_BLANK) / 6)
#define	C62EMU_CLOCK_AURORA			((C62EMU_MCLK_H_ACTIVE + C62EMU_MCLK_H_BLANK) / 1)
#define	C62EMU_CLOCK_CPU_H_ACTIVE	(C62EMU_MCLK_H_ACTIVE / 2)
#define	C62EMU_CLOCK_CPU_H_BLANK	(C62EMU_MCLK_H_BLANK / 2)
#define	C62EMU_CLOCK_CPU_V_BLANK	(C62EMU_MCLK_V_BLANK / 2)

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

namespace c62emu {
namespace c6261 {


//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: VCEコア 
//			: Auroraラスタライザ 
//			: CPU
//			: SB PSG
//			: 7upA
//			: 7upB
//			: Aurora
//			: King 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(
	IClock *cpu,
	IClock *psg,
	IVce *vce,
	IVdcSelector *vdcsel,
	IVdc *supa,
	IVdc *supb,
	IVdc *aur,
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

	// test
	mReg->setReg(C6261_REG_CR, 0x0301);
	mReg->setReg(C6261_REG_PRI1, 0x0576);
	mReg->setReg(C6261_REG_PRI2, 0x1234);

	// 白 
	for (s32 i = 1; i < 16; i++) {
		mPltt->write(i, ((i*0x11)<<8)|0x88);
	}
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

		// サイクルをラスター期間分進ませる 
		//mCpu->onClock(C62EMU_CLOCK_CPU_H_ACTIVE);
		
		// ビデオデバイスの処理 
		mVdcBusSel->process();
		mKing->process();

		// 水平同期  
		mVdcBusSel->onHsync(line);
		mKing->onHsync(line);

		// 非表示状態にする 
		mReg->SET_SR_DISP(0);
		
		// CPUサイクルを水平同期期間分進ませる 
		//mCpu->onClock(C62EMU_CLOCK_CPU_H_BLANK);
		mPsg->onClock(C62EMU_CLOCK_PSG);
		mAurora->onClock(C62EMU_CLOCK_AURORA);
		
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
	mVdcBusSel->onVsync();
	mKing->onVsync();

	// 非表示状態にする 
	mReg->SET_SR_DISP(0);

	// CPUサイクルを水平同期期間分進ませる 
	//mCpu->onClock(C62EMU_CLOCK_CPU_V_BLANK);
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
		//mCpu->onClock(C62EMU_CLOCK_CPU_H_ACTIVE);
		
		// ビデオデバイスの処理 
		mVdcBusSel->process();
		mKing->process();

		// 水平同期  
		mVdcBusSel->onHsync(raster);
		mKing->onHsync(raster);

		// 非表示状態にする 
		mReg->SET_SR_DISP(0);
		
		// CPUサイクルを水平同期期間分進ませる 
		//mCpu->onClock(C62EMU_CLOCK_CPU_H_BLANK);
		mPsg->onClock(C62EMU_CLOCK_PSG);
		mAurora->onClock(C62EMU_CLOCK_AURORA);
		
		// IVceに現状のレジスタを渡しておく 
		if ((raster >= 22) && (raster <= 261)) {
			s32 line = raster - 22;
			mVce->latchRaster(line, mReg->get(), mPltt->get());
		}
	}

	// 垂直同期を送る 
	mVdcBusSel->onVsync();
	mKing->onVsync();

	// 非表示状態にする 
	mReg->SET_SR_DISP(0);

	// CPUサイクルを水平同期期間分進ませる 
	//mCpu->onClock(C62EMU_CLOCK_CPU_V_BLANK);
}

}	// c6261
}	// c62emu
	
