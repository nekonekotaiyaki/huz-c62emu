//--------------------------------------------------------------------------------------------------
// File		: sdl2_audio.h
// Desc		: SDL2を使ったオーディオ処理 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL2_AUDIO_H__
#define	__C62EMU_SDL2_AUDIO_H__

#include "interface/iaudio.h"
#include <SDL2/SDL.h>

namespace c62emu {

class SDLAudio : public IAudio {
public:
	SDLAudio();
	virtual ~SDLAudio();

	virtual s32 init(s32 sampleRate, u32 channels) override;
	virtual void shutdown() override;
	virtual void suspend() override;
	virtual void resume() override;
	virtual void attachSource(ISoundBox *mixer) override {
		mMixer = mixer;
	}

	inline ISoundBox *mixer() {
		return (mMixer);
	}

private:
	ISoundBox	*mMixer;
	SDL_AudioDeviceID	mDevice;
	s32	mChannels;
};

}	// c62emu


#endif	// __C62EMU_SDL2_AUDIO_H__


