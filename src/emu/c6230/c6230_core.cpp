//--------------------------------------------------------------------------------------------------
// File		: c6230_core.cpp
// Desc		: SOUNDBOX コア 
//--------------------------------------------------------------------------------------------------
#include "c6230_core.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

namespace c62emu {
namespace c6230 {

//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: オーディオミキサー  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(ISoundBox *mixer)
{
	mReg = new Register();
	mPsg = new Psg(mReg);
	mAdp = new Adpcm(mReg);
	mLineIn = new LineIn(mReg);

	// 破棄しちゃだめ 
	mMixer = mixer;

	// ミキシング比（ADPCM#1 : ADPCM#2 : LINE : PSG = 1 : 1 : 1 : 2。PSGは6ch分）
	if (mMixer) {
		mMixer->setWeight(C62EMU_SB_INPUT_ADPCM, 1);	// #1,#2
		mMixer->setWeight(C62EMU_SB_INPUT_LINE, 1);		// line-in
		mMixer->setWeight(C62EMU_SB_INPUT_PSG, 2);		// 6ch
	}
	memset(mOut, 0, sizeof(mOut));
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
	mLineIn->reset();
	
	// ADPCM, PCMのみ0クリア 
	mReg->setReg(C6230_REG_ADP_CR, 0);
	mReg->setReg(C6230_REG_ADP_VOLL0, 0);
	mReg->setReg(C6230_REG_ADP_VOLR0, 0);
	mReg->setReg(C6230_REG_ADP_VOLL1, 0);
	mReg->setReg(C6230_REG_ADP_VOLR1, 0);
	mReg->setReg(C6230_REG_PCM_VOLL, 0);
	mReg->setReg(C6230_REG_PCM_VOLR, 0);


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
	SendToMixer(mAdp, C62EMU_SB_INPUT_ADPCM);
	SendToMixer(mPsg, C62EMU_SB_INPUT_PSG);

	// CD-DA。44.1kHz 
	if (mLineIn->frameCount() == 0) {
		mLineIn->settleVolume();
	}
	SendToMixer(mLineIn, C62EMU_SB_INPUT_LINE);
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: IRegPort（CPUバス。書き込み専用。読み出しは実装しない）
// Param	: C6230_REG_*
//			: 値は下位8ビットだけを使う 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeReg(u32 no, u16 data)
{
	if (no <= C6230_REG_PSG_LFOCR) {
		mPsg->writeReg((u8)no, (u8)data);
		return;
	}
	mReg->setReg((u8)no, (u8)data);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// SendToMixer
// Desc		: ISourceのフレームそs16へクランプして指定した入力口へ渡す 
// Param	: 音源 
//			: 入力口 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::SendToMixer(ISource *src, u32 input)
{
	u32 n = src->frameCount();
	const s32 *frames = src->frames();

	// L+Rのデータをコピー 
	for (u32 i = 0; i < n * 2; i++) {
		s32 v = frames[i];
		mOut[i] = (s16)((v < -32768) ? -32768 : ((v > 32767) ? 32767 : v));
	}
	src->clearFrames();

	// ADPCM: 31.47kHz、s16ステレオ、nフレーム 
	// PSG  : 44.1kHzで生成済み。ミキサーへそのまま渡す。 
	if (mMixer && (n > 0)) {
		mMixer->write(input, mOut, (s32)n);
	}
}

}	// c6230
}	// c62emu

