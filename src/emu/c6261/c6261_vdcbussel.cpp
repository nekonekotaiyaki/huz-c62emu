//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcbussel.cpp
// Desc		: New鉄 VDバスセレクター  
//--------------------------------------------------------------------------------------------------
#include "c6261_vdcbussel.h"
#include "emu/clock_timing.h"
#include <stdio.h>

namespace c62emu {
namespace c6261 {


//--------------------------------------------------------------------------------------------------
// VdcBusSelector
// Desc		: コンストラクタ 
// Param	: HuC6270A
//			: HuC6270B
//			: HuC6273
//			: HuC6273セレクト 
//			: セレクター 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VdcBusSelector::VdcBusSelector(
	IVideoDevice *supa,
	IVideoDevice *supb,
	IVideoDevice *aur,
	IAuroraSelect *aurSel,
	IVdcSelector *selector)
{
	// 破棄しちゃだめ 
	mAurSel = aurSel;
	mSelector = selector;
	
	mUse7MHz = false;

	// バス 
	mSupBus = new SupBus(supa, supb);
	mAurBus = new AurBus(aur);
}
//--------------------------------------------------------------------------------------------------
// ~VdcBusSelector
// Desc		: なし 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VdcBusSelector::~VdcBusSelector()
{
	delete mSupBus;
	delete mAurBus;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::reset()
{
	mSupBus->reset();
	mAurBus->reset();
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: ドットクロック 
// Param	: サイクル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::onDotClock(u32 cycles)
{
	mUse7MHz = (cycles == C62EMU_CLOCK_DCLK_320);
	mSupBus->onDotClock(cycles);
	mAurBus->onDotClock(cycles);
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::onHsync()
{
	mSupBus->onHsync();
	mAurBus->onHsync();
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::onVsync()
{
	mSupBus->onVsync();
	mAurBus->onVsync();
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータをVCEに流す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::kickVideo()
{
	// HuC6273は、下位の6270インターフェースに置き換わる形で接続される。
	// 上位（70A）はSELに関わらずそのまま。 
	bool auroraSelected = mAurSel->selected();
	IVideoDevice *high = mSupBus->supA();
	IVideoDevice *low = auroraSelected ? mAurBus->aur() : mSupBus->supB();

	// 各デバイスが1画面分のデータを出力 
	high->kickVideo();
	low->kickVideo();
 
	// 各デバイス面から出力面を作って転送  
	mSelector->dispatch(auroraSelected, mUse7MHz);
}

}	// c6261
}	// c62emu

