//--------------------------------------------------------------------------------------------------
// File		: sdl2_audio.h
// Desc		: SDL2を使ったオーディオ処理 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL2_AUDIO_H__
#define	__C62EMU_SDL2_AUDIO_H__

#include "interface/iaudio.h"

namespace c62emu {

class SDLAudio : public IAudio {
public:
	SDLAudio();
	virtual ~SDLAudio();

	virtual s32 init(s32 sampleRate, u32 channels) override;
	virtual void shutdown() override;

	virtual void setCallback(AudioPullCallback callback, void *userdata) override;

	virtual void suspend() override;
	virtual void resume() override;

};

}	// c62emu


#endif	// __C62EMU_SDL2_AUDIO_H__


