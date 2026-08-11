//--------------------------------------------------------------------------------------------------
// File		: sdl2_input.h
// Desc		: SDL2を使った入力処理 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL2_INPUT_H__
#define	__C62EMU_SDL2_INPUT_H__

#include "interface/iinput.h"

namespace c62emu {

class SDLInput : public IInput {
public:
	SDLInput();
	virtual ~SDLInput();

	s32 init() override;
	void shutdown() override;

	bool isButtonDown(s32 player, s32 button) override;
	void updateJoystickStatus(bool connected) override;
};

}	// c62emu


#endif	// __C62EMU_SDL2_INPUT_H__

