//--------------------------------------------------------------------------------------------------
// File		: sb_mixer.h
// Desc		: SOUNDBOX オーディオミキサー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SB_MIXER_H__
#define	__C62EMU_SB_MIXER_H__

#include "common/types.h"
#include "interface/isoundbox.h"
#include "sb_resampled_input.h"

namespace c62emu {

class SbMixer : public ISoundBox {
public:
	SbMixer();
	virtual ~SbMixer();

	virtual void setWeight(u32 input, s32 weight) override;
	virtual void write(u32 input, const s16 *stream, s32 numSamples) override;	
	virtual void read(s16 *stream, s32 numSamples) override;	

	// ADPCM入力のリングの残量 
	inline u32 fillFrames() {
		return (mAdp->fillFrames());
	}

#ifdef C62EMU_DEBUG
	inline u32 overruns() {
		return (mAdp->overruns());
	}
	inline u32 underruns() {
		return (mAdp->underruns());
	}
#endif

private:
	SbResampledInput	*mAdp;
	SbResampledInput	*mPsg;
	SbResampledInput	*mLine;

	// 入力口毎の書き込み 
	s32	mWeight[3];
	s16	mAdpBuff[SB_MAX_PULL * 2];
	s16	mPsgBuff[SB_MAX_PULL * 2];
	s16	mLineBuff[SB_MAX_PULL * 2];
};

// アクセス関数 
SbMixer *CreateSbMixer();

}	// c62emu

#endif	// __C62EMU_SB_MIXER_H__
		
