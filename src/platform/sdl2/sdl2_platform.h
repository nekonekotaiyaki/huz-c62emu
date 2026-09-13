//--------------------------------------------------------------------------------------------------
// File		: sdl2_platform.h
// Desc		: SDL2を使ったプラットフォーム処理    
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL2_PLATFORM_H__
#define	__C62EMU_SDL2_PLATFORM_H__

#include "interface/iplatform.h"

namespace c62emu {

class SDLPlatform : public IPlatform {
public:
	SDLPlatform();
	virtual ~SDLPlatform();

	virtual void pumpEvents() override;
	virtual bool isRunning() override;
};

}	// c62emu


#endif	// __C62EMU_SDL2_PLATFORM_H__

