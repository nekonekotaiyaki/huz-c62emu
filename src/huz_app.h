//--------------------------------------------------------------------------------------------------
// File		: huz_app.h
// Desc		: アプリメイン  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_HUZ_APP_H__
#define	__C62EMU_HUZ_APP_H__

#include "common/types.h"
#include "platform/sdl2/sdl2_window.h"
#include "platform/sdl2/sdl2_input.h"
#include "platform/sdl2/sdl2_audio.h"
#include "platform/sdl2/sdl2_platform.h"
#include "render/d3d12/d3d12_graphics.h"
#include "emu/machine.h"

namespace c62emu {

class huzApp {
public:
	huzApp();
	virtual ~huzApp();

	s32 init();
	void shutdown();
	void run();
	
private:
	Machine	*mMachine;
	SDLWindow	*mWindow;
	SDLInput	*mInput;
	SDLAudio	*mAudio;
	SDLPlatform	*mPlatform;
	D3D12Graphics	*mGraphics;
	bool	mInitialized;
};

}	// c62emu

#endif	// __C62EMU_HUZ_APP_H__

