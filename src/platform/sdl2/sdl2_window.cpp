//--------------------------------------------------------------------------------------------------
// File		: sdl2_window.cpp
// Desc		: SDL2を使ったウィンドウ処理 
//--------------------------------------------------------------------------------------------------
#include "sdl2_window.h"
#include "common/logger.h"
#include <SDL_syswm.h>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// SDLWindow
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLWindow::SDLWindow()
{
	mWindow = nullptr;
	mIsRunning = false;
}
//--------------------------------------------------------------------------------------------------
// ~SDLWindow
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLWindow::~SDLWindow()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 	 
// Param	: ウィンドウ幅 
//			: ウィンドウ高さ 
//			: ウィンドウタイトル名 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SDLWindow::init(s32 w, s32 h, const char *title)
{
	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		C62EMU_LOG_ERROR("sdl2", "SDL_Init failed.: %s", SDL_GetError());
		return (-1);
	}

	mWindow = SDL_CreateWindow(
		title,
		SDL_WINDOWPOS_CENTERED,
		SDL_WINDOWPOS_CENTERED,
		w,
		h,
		SDL_WINDOW_SHOWN);
	if (!mWindow) {
		C62EMU_LOG_ERROR("sdl2", "SDL_CreateWindow failed.: %s", SDL_GetError());
		return (-1);
	}
	mIsRunning = true;
	C62EMU_LOG_INFO("sdl2", "window created: %dx%d (%s)", w, h, title);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了 
// Param	: なし 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
void SDLWindow::shutdown()
{
	if (mWindow) {
		SDL_DestroyWindow(mWindow);
		mWindow = nullptr;
		C62EMU_LOG_INFO("sdl2", "wndow destroyed.");
	}
	SDL_Quit();
}
//--------------------------------------------------------------------------------------------------
// pumpEvents
// Desc		: OSのイベント処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLWindow::pumpEvents()
{
	SDL_Event ev;
	while (SDL_PollEvent(&ev)) {
		if (ev.type == SDL_QUIT) {
			C62EMU_LOG_DEBUG("sdl2", "quit event receive.");
			mIsRunning = false;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// nativeHandle
// Desc		: ネイティブハンドルを返す 
// Param	: なし 
// Return	: ハンドル 
//--------------------------------------------------------------------------------------------------
void *SDLWindow::nativeHandle()
{
	SDL_SysWMinfo wmInfo;
	SDL_VERSION(&wmInfo.version);
	SDL_GetWindowWMInfo(mWindow, &wmInfo);
	return ((void*)wmInfo.info.win.window);
}

}	// c62emu

