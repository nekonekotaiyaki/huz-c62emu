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

	s32 init(s32 sampleRate, u32 channels) override;
	void shutdown() override;

	void setCallback(AudioPullCallback callback, void *userdata) override;

	void suspend() override;
	void resume() override;

};

}	// c62emu


#endif	// __C62EMU_SDL2_AUDIO_H__


