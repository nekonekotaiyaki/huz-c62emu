//--------------------------------------------------------------------------------------------------
// File		: sb_mixer.h
// Desc		: SOUNDBOX オーディオミキサー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SB_MIXER_H__
#define	__C62EMU_SB_MIXER_H__

#include "common/types.h"
#include "interface/isoundbox.h"

namespace c62emu {

class SbMixer : public ISoundBox {
public:
	SbMixer();
	virtual ~SbMixer();

	virtual void write(const s16 *stream, s32 numSamples) override;	
	virtual void read(s16 *stream, s32 numSamples) override;	
private:
};

// アクセス関数 
SbMixer *CreateSbMixer();

}	// c62emu

#endif	// __C62EMU_SB_MIXER_H__
		
