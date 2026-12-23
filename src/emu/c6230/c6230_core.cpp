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
	mLineIn = new LineIn();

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

	// adp test
	{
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

	// psg test
	{
		// メインアンプレベル 
		mPsg->writeReg(C6230_REG_PSG_MAL, 0xff);

		// ch5 noise
		mPsg->writeReg(C6230_REG_PSG_CHSEL, 4);
		mPsg->writeReg(C6230_REG_PSG_PAN, 0xff);	// 右 
		mPsg->writeReg(C6230_REG_PSG_NOISE, 0x98);	// NE=1, 周波数=0x18
		mPsg->writeReg(C6230_REG_PSG_AL, 0x8f);

		// ch1
		mPsg->writeReg(C6230_REG_PSG_CHSEL, 0);
		mPsg->writeReg(C6230_REG_PSG_PAN, 0xff);
		mPsg->writeReg(C6230_REG_PSG_FRQL, 0xfc);
		mPsg->writeReg(C6230_REG_PSG_FRQH, 0x01);
		for (s32 i = 0; i < 16; i++) {
			mPsg->writeReg(C6230_REG_PSG_WAVE, 0x1f);
		}
		for (s32 i = 0; i < 16; i++) {
			mPsg->writeReg(C6230_REG_PSG_WAVE, 0x0);
		}
		mPsg->writeReg(C6230_REG_PSG_AL, 0x8f);

		// LFO
		mPsg->writeReg(C6230_REG_PSG_LFOCR, 0x81);
		mPsg->writeReg(C6230_REG_PSG_LFOFRQ, 0x2c);
		mPsg->writeReg(C6230_REG_PSG_LFOCR, 0x01);

		// ch2
		mPsg->writeReg(C6230_REG_PSG_CHSEL, 1);
		mPsg->writeReg(C6230_REG_PSG_PAN, 0xff);
		mPsg->writeReg(C6230_REG_PSG_FRQL, 0xfc);
		mPsg->writeReg(C6230_REG_PSG_FRQH, 0x01);
		for (s32 i = 0; i < 16; i++) {
			mPsg->writeReg(C6230_REG_PSG_WAVE, 0x1f);
		}
		for (s32 i = 0; i < 16; i++) {
			mPsg->writeReg(C6230_REG_PSG_WAVE, 0x0);
		}
		mPsg->writeReg(C6230_REG_PSG_AL, 0x8f);

#if 0
		// ch3
		mPsg->writeReg(C6230_REG_PSG_CHSEL, 2);
		mPsg->writeReg(C6230_REG_PSG_PAN, 0xff);
		mPsg->writeReg(C6230_REG_PSG_AL, 0xcf);
		for (s32 i = 0; i < 16; i++) {
			mPsg->writeReg(C6230_REG_PSG_WAVE, 0x1f);
		}
		for (s32 i = 0; i < 16; i++) {
			mPsg->writeReg(C6230_REG_PSG_WAVE, 0x0);
		}
#endif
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
	SendToMixer(mAdp, C62EMU_SB_INPUT_ADPCM);
	SendToMixer(mPsg, C62EMU_SB_INPUT_PSG);

	// CD-DA。44.1kHz なので PSG と同じくそのまま渡す 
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

