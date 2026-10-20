//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcbussel.cpp
// Desc		: New鉄 VDバスセレクター  
//--------------------------------------------------------------------------------------------------
#include "c6261_vdcbussel.h"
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
	IVdc *supa, IVdc *supb, IVdc *aur, IAuroraSelect *aurSel, IVdcSelector *selector)
{
	// 破棄しちゃだめ 
	mAurSel = aurSel;
	mSelector = selector;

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
// onVsync
// Desc		: 垂直同期コールバック 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::onVsync()
{
	mSupBus->onVsync();
	mAurBus->onVsync();

	// HuC6273は、下位の6270インターフェースに置き換わる形で接続される。
	// 上位（70A）はSELに関わらずそのまま。 
	bool auroraSelected = mAurSel->selected();
	IVdc *high = mSupBus->supA();
	IVdc *low = auroraSelected ? mAurBus->aur() : mSupBus->supB();

	// 各デバイスが1画面分のデータを出力 
	high->output();
	low->output();
 
	// 各デバイス面から出力面を作って転送  
	mSelector->dispatch(auroraSelected);
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期コールバック 
// Param	: ラスター番号  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void VdcBusSelector::onHsync(s32 raster)
{
	mSupBus->onHsync(raster);
	mAurBus->onHsync(raster);
}

}	// c6261
}	// c62emu

