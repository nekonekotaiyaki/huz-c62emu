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
//			: Vdcセレクターインターフェース 
//			: 7UPA ラスタライザインターフェース 
//			: 7UPB ラスタライザインターフェース 
//			: AURORA ラスタライザインターフェース 
//			: KING ラスタライザインターフェース 
//			: RAINBOW ラスタライザインターフェース 
//			: SOUNDBOX インターフェース 
//			: 入力インターフェース 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Machine::Machine(
	IVce *vce,
	IVdcSelector *vdcsel,
	IRasterizer *supa,
	IRasterizer *supb,
	IRasterizer *aur,
	IRasterizer *king,
	IRasterizer *rain,
	ISoundBox *sb,
	IInput *input)
{
	// パッド入力 
	mInput = input;

	// SoundBox
	mSB = new c6230::Core(sb);

	// ビデオデバイス 
	mSUP[0] = new c6270::Core(static_cast<ISupRasterizer*>(supa));
	mSUP[1] = new c6270::Core(static_cast<ISupRasterizer*>(supb));
	mAURORA = new c6273::Core(static_cast<IAurRasterizer*>(aur));

	// RAINBOW は K-BUS(KR) のレシーバーとして KING に接続する。VSYNC などは入らない 
	mRAINBOW = new c6271::Core(static_cast<IRainRasterizer*>(rain));
	mKING = new c6272::Core(static_cast<IKingRasterizer*>(king), mRAINBOW, mSB->adpcm());

	// アタッチ 
	vce->attachVideoDevice(
		vdcsel,
		static_cast<IKingRasterizer*>(king),
		static_cast<IRainRasterizer*>(rain));

	// New鉄観音 
	mNT = new c6261::Core(
		nullptr,
		mSB->psg(),
		vce,
		vdcsel,
		mSUP[0],
		mSUP[1],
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
	delete mSB;
	delete mSUP[0];
	delete mSUP[1];
	delete mKING;
	delete mRAINBOW;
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
	mNT->reset();
	mSUP[0]->reset();
	mSUP[1]->reset();
	mAURORA->reset();
	mRAINBOW->reset();
	mKING->reset();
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

