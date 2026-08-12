//--------------------------------------------------------------------------------------------------
// main.cpp
// Desc		: エントリー 
//--------------------------------------------------------------------------------------------------
#include "common/logger.h"
#include "platform/sdl2/sdl2_window.h"
#include "platform/sdl2/sdl2_platform.h"
#include "platform/sdl2/sdl2_platform.h"
#include "render/d3d12/d3d12_graphics.h"

#define	APP_NAME	"huz"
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
	c62emu::SDLWindow window;
	s32 result = window.init(256 * 2, 240 * 2, APP_TITLE);
	if (result < 0) {
		return (-1);
	}

	c62emu::SDLPlatform platform;
	platform.setWindow(&window);

	c62emu::D3D12Graphics graphics;
	result = graphics.init(
		window.nativeHandle(),
		window.width(),
		window.height(),
		false);
	if (result < 0) {
		return (-1);
	}

	while (platform.isRunning()) {
		platform.pumpEvents();
		graphics.drawFrame(0.0);
	}

	// 破棄 
	graphics.shutdown();
	window.shutdown();

	return (0);
}
