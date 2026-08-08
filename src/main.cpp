//--------------------------------------------------------------------------------------------------
// main.cpp
// Desc		: エントリー 
//--------------------------------------------------------------------------------------------------
#include "platform/sdl2/sdl2_window.h"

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
	c62emu::SDLWindow window;
	s32 result = window.init(256 * 2, 240 * 2, APP_TITLE);
	if (result < 0) {
		return (-1);
	}
	while (window.isRunning()) {
		window.pumpEvents();
	}
	return (0);
}
