//--------------------------------------------------------------------------------------------------
// File		: c6230_core.cpp
// Desc		: SOUNDBOX コア 
//--------------------------------------------------------------------------------------------------
#include "c6230_core.h"
#include <stdio.h>
#include <math.h>

namespace c62emu {
namespace c6230 {

namespace {

	// ミキシング比（ADPCM#1 : ADPCM#2 : LINE : PSG = 1 : 1 : 1 : 2。PSGは6ch分）
	// ADPCM#1/#2 は Adpcm の中で1:1に加算済み。全体のゲインは仕様で決まらないので、正規化しない。
	// LINE/PSG を足すときは、ここで重み付きで加算してからクランプする 
	const s32 WEIGHT_ADPCM = 1;
 
	inline s16 Clamp16(s32 v) {
		return ((s16)((v < -32768) ? -32768 : ((v > 32767) ? 32767 : v)));
	}
}

//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: オーディオミキサー  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(ISoundBox *mixer)
{
	mReg = new Register();
	mPsg = new Psg();
	mAdp = new Adpcm(mReg);
	mLineIn = new LineIn();

	// 破棄しちゃだめ 
	mMixer = mixer;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mPsg;
	delete mAdp;
	delete mLineIn;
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
	// ADPCMをリセット 
	mAdp->reset();
	
	// ADPCM, PCMのみ0クリア 
	mReg->setReg(C6230_REG_ADP_CR, 0);
	mReg->setReg(C6230_REG_ADP_VOLL0, 0);
	mReg->setReg(C6230_REG_ADP_VOLR0, 0);
	mReg->setReg(C6230_REG_ADP_VOLL1, 0);
	mReg->setReg(C6230_REG_ADP_VOLR1, 0);
	mReg->setReg(C6230_REG_PCM_VOLL, 0);
	mReg->setReg(C6230_REG_PCM_VOLR, 0);

	// test
	u8 div = 1;
	u8 linear = C6230_ADP_CR_LINEAR1;
	mReg->setReg(C6230_REG_ADP_CR, div | linear);
	mReg->setReg(C6230_REG_ADP_VOLL1, 0x3f);
	mReg->setReg(C6230_REG_ADP_VOLR1, 0x3f);
	printf("c6230::Core::reset: cr=%x, vol=%x,%x\n",
		mReg->getReg(C6230_REG_ADP_CR),
		mReg->getReg(C6230_REG_ADP_VOLL1),
		mReg->getReg(C6230_REG_ADP_VOLR1));
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 更新処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::process()
{
	u32 n = mAdp->frameCount();
	const s32 *src = mAdp->frames();

	// L+Rのデータをコピー 
	for (u32 i = 0; i < n*2; i++) {
		mOut[i] = Clamp16(src[i] * WEIGHT_ADPCM);
	}
	mAdp->clearFrames();

	// 31.47kHz、s16ステレオ、nフレーム 
	if (mMixer && (n > 0)) {
		mMixer->write(mOut, (s32)n);
	}
}

}	// c6230
}	// c62emu

