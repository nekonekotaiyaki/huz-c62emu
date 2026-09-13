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

	virtual s32 init(s32 w, s32 h, const char *title) override;
	virtual void shutdown() override;
	virtual void requestClose() override;
	virtual void *nativeHandle() override;

	virtual inline bool isRunning() override  {
		return (mIsRunning);
	}
	virtual inline s32 width() override {
		return (mWidth);
	}
	virtual inline s32 height() override {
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
