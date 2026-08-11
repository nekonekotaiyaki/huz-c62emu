//--------------------------------------------------------------------------------------------------
// main.cpp
// Desc		: エントリー 
//--------------------------------------------------------------------------------------------------
#include "common/logger.h"
#include "platform/sdl2/sdl2_window.h"
#include "platform/sdl2/sdl2_platform.h"

#define	APP_NAME	"c62emu"
#define	APP_VERSION	"0.0.1"
#define	APP_TITLE	APP_NAME " v" APP_VERSION


//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ 
// Param	: おまじない 
// Return	: おまじない 
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	// 開始 
	C62EMU_LOG_INFO("system", "start initialzing...");

	c62emu::SDLWindow window;
	s32 result = window.init(256 * 2, 240 * 2, APP_TITLE);
	if (result < 0) {
		return (-1);
	}

	c62emu::SDLPlatform platform;
	platform.setWindow(&window);

	while (platform.isRunning()) {
		platform.pumpEvents();
	}

	C62EMU_LOG_INFO("system", "start ending...");
	return (0);
}
