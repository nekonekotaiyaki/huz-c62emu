//--------------------------------------------------------------------------------------------------
// File		: machine.cpp
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#include "machine.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Machine
// Desc		: コンストラクタ 
// Param	: ビデオカラーエンコーダーインターフェース 
//			: SOUNDBOX インターフェース 
//			: 入力インターフェース 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Machine::Machine(
	IVce *vce,
	IRasterizer *rasterizer,
	ISoundBox *sb,
	IInput *input)
{
	mInput = input;

	// SoundBox
	mSB = new c6230::Core(sb);

	// ビデオデバイス 
	mKING = new c6272::Core(nullptr, mSB->adpcm());
	mAURORA = new c6273::Core(rasterizer);

	// 発振器 
	mOscillator = new Oscillator();
	//mOscillator->attach(nullptr, 2);	// 21.475MHz
	mOscillator->attach(mSB->psg(), 6);	// 7.16MHz
	mOscillator->attach(mAURORA, 1);	// 42.95MHz

	// New鉄観音 
	mNT = new c6261::Core(
		mOscillator,
		vce,
		nullptr,	// supA
		nullptr,	// supB
		mAURORA,
		mKING);
}
//--------------------------------------------------------------------------------------------------
// ~Machine
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Machine::~Machine()
{
	delete mOscillator;
	delete mSB;
	delete mKING;
	delete mAURORA;
	delete mNT;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::reset()
{
	mOscillator->reset();
	mNT->reset();
	mKING->reset();
	mAURORA->reset();
	mSB->reset();
}
//--------------------------------------------------------------------------------------------------
// run
// Desc		: エミュレーション処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Machine::run()
{
	// NTが最初 
	mNT->process();

	// 後のもの 
	mSB->process();
}

}	// c62emu

