//--------------------------------------------------------------------------------------------------
// File		: sb_mixer.cpp
// Desc		: SOUNDBOX オーディオミキサー 
//--------------------------------------------------------------------------------------------------
#include "sb_mixer.h"
#include "common/logger.h"
#include <samplerate.h>
#include <math.h>
#include <stdio.h>

namespace c62emu {

namespace {

	// 入力の公称レート（Hz）。ADPCMは水平周波数（15.734kHz）の2倍 
	const double ADPCM_RATE = 15734.27 * 2.0;
	const double PSG_RATE = 44100.0;
	const double LINE_RATE = 44100.0;

	inline s16 Clamp16(s32 v) {
		return ((s16)((v < -32767) ? -32767 : ((v > 32767) ? 32767 : v)));
	}
}

//--------------------------------------------------------------------------------------------------
// SbMixer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbMixer::SbMixer()
{
	mAdp = new SbResampledInput(ADPCM_RATE);
	mPsg = new SbResampledInput(PSG_RATE);
	mLine = new SbResampledInput(LINE_RATE);

	// 重みはemu側 
	mWeight[C62EMU_SB_INPUT_ADPCM] = 0;
	mWeight[C62EMU_SB_INPUT_LINE] = 0;
	mWeight[C62EMU_SB_INPUT_PSG] = 0;
}
//--------------------------------------------------------------------------------------------------
// ~SbMixer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbMixer::~SbMixer()
{
	delete mAdp;
	delete mPsg;
	delete mLine;
}
//--------------------------------------------------------------------------------------------------
// setWeight
// Desc		: 入力口の合成比率を設定する 
// Param	: 入力口 
//			: 重み 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::setWeight(u32 input, s32 weight)
{
	if (input < 3) {
		mWeight[input] = weight;
	}
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: バッファに書き込む 
// Param	: 入力口  
//			: 書き込み元ストリーム 
//			: サンプル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::write(u32 input, const s16 *stream, s32 numSamples)
{
	switch (input) {
	case C62EMU_SB_INPUT_ADPCM: mAdp->write(stream, numSamples); break;
	case C62EMU_SB_INPUT_PSG:	mPsg->write(stream, numSamples); break;
	case C62EMU_SB_INPUT_LINE:	mLine->write(stream, numSamples); break;
	}
}
//--------------------------------------------------------------------------------------------------
// read
// Desc		: バッファから読み出す 
// Param	: 読み出し元ストリーム 
//			: サンプル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::read(s16 *stream, s32 numSamples)
{
	s32 done = 0;
	while (done < numSamples) {
		s32 n = numSamples - done;
		if (n > SB_MAX_PULL) {
			n = SB_MAX_PULL;
		}
		mAdp->pull(mAdpBuff, n);
		mPsg->pull(mPsgBuff, n);
		mLine->pull(mLineBuff, n);

		s16 *dest = stream + done * 2;
		for (s32 i = 0; i < n * 2; i++) {
			s32 v = (mAdpBuff[i] * mWeight[C62EMU_SB_INPUT_ADPCM])
				  + (mPsgBuff[i] * mWeight[C62EMU_SB_INPUT_PSG])
				  + (mLineBuff[i] * mWeight[C62EMU_SB_INPUT_LINE]);
			dest[i] = (s16)((v < -32768) ? -32768 : ((v > 32767) ? 32767 : v));
		}
		done += n;
	}
}

// アクセス関数 
SbMixer *CreateSbMixer()
{
	SbMixer *mixer = new SbMixer();
	return (mixer);
}

}	// c62emu

