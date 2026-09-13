//--------------------------------------------------------------------------------------------------
// File		: sdl2_timer.h
// Desc		: SDL2を使ったタイマー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL_TIMER_H__
#define	__C62EMU_SDL_TIMER_H__

#include "common/types.h"
#include "interface/itimer.h"

namespace c62emu {

class SDLTimer : public ITimer {
public:
	SDLTimer();
	virtual ~SDLTimer();

	virtual double tick() override;
	virtual void sleep(u32 ms) override;

	virtual inline u64 freq() override {
		return (mFreq);
	}
};

}	// c62emu

#endif	//__C62EMU_SDL_TIMER_H__

