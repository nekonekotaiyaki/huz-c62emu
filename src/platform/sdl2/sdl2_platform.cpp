//--------------------------------------------------------------------------------------------------
// File		: sdl2_platform.cpp
// Desc		: SDL2を使ったプラットフォーム処理 
//--------------------------------------------------------------------------------------------------
#include "sdl2_platform.h"
#include "common/logger.h"
#include <SDL2/SDL.h>


namespace c62emu {

//--------------------------------------------------------------------------------------------------
// SDLPlatform
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLPlatform::SDLPlatform()
{
}
//--------------------------------------------------------------------------------------------------
// ~SDLPlatform
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLPlatform::~SDLPlatform()
{
}
//--------------------------------------------------------------------------------------------------
// pumpEvents
// Desc		: SDLイベント処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLPlatform::pumpEvents()
{
	SDL_Event ev;
	while (SDL_PollEvent(&ev)) {
		switch (ev.type) {
		case SDL_QUIT:
			if (mWindow) {
				mWindow->requestClose();
			}
			break;

		case SDL_KEYDOWN:
			if (ev.key.keysym.sym == SDLK_ESCAPE) {
#ifdef C62EMU_DEBUG
				if (mWindow) {
					mWindow->requestClose();
				}
#endif
			}
			break;

		case SDL_WINDOWEVENT:
			switch (ev.window.event) {
			case SDL_WINDOWEVENT_FOCUS_GAINED:
			case SDL_WINDOWEVENT_RESTORED:
				if (mInput) {
					mInput->updateJoystickStatus(true);
				}
				if (mAudio) {
					mAudio->resume();
				}
				break;

			case SDL_WINDOWEVENT_FOCUS_LOST:
			case SDL_WINDOWEVENT_MINIMIZED:
				if (mInput) {
					mInput->updateJoystickStatus(false);
				}
				if (mAudio) {
					mAudio->suspend();
				}
				break;
			}
			break;

		case SDL_JOYDEVICEADDED:
			if (mInput) {
				mInput->updateJoystickStatus(true);
			}
			break;

		case SDL_JOYDEVICEREMOVED:
			if (mInput) {
				mInput->updateJoystickStatus(false);
			}
			break;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// isRunning
// Desc		: 処理中かどうか 
// Param	: なし 
// Return	: 真=処理中 
//			: 偽=停止 
//--------------------------------------------------------------------------------------------------
bool SDLPlatform::isRunning()
{
	if (!mWindow) {
		C62EMU_LOG_WARN("sdl2", "SDLPlatform::isRunning() called with no window set.");
		return (false);
	}
	return (mWindow->isRunning());
}

}	// c62emu

