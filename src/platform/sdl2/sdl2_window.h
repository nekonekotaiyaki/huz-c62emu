//--------------------------------------------------------------------------------------------------
// File		: sdl2_window.h
// Desc		: SDL2を使ったウィンドウ処理 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL2_WINDOW_H__
#define	__C62EMU_SDL2_WINDOW_H__

#include "interface/iwindow.h"
#include <SDL2/SDL.h>

namespace c62emu {

class SDLWindow : public IWindow {
public:
	SDLWindow();
	virtual ~SDLWindow();

	s32 init(s32 w, s32 h, const char *title) override;
	void shutdown() override;
	void requestClose() override;
	void *nativeHandle() override;

	inline bool isRunning() override  {
		return (mIsRunning);
	}
	inline s32 width() override {
		return (mWidth);
	}
	inline s32 height() override {
		return (mHeight);
	}

private:
	SDL_Window	*mWindow;
	bool		mIsRunning;
	s32	mWidth;
	s32	mHeight;
};

}	// c62emu

#endif	// __C62EMU_SDL2_WINDOW_H__
