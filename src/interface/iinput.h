//--------------------------------------------------------------------------------------------------
// File		: iinput.h
// Desc		: 入力用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IINPUT_H__
#define	__C62EMU_IINPUT_H__

#include "common/types.h"

namespace c62emu {

class IInput {
public:
	IInput() { }
	virtual ~IInput() { }

	virtual s32 init() = 0;
	virtual void shutdown() = 0;

	virtual bool isButtonDown(s32 player, s32 button) = 0;

	virtual void updateJoystickStatus(bool connected) = 0;

};

}	// c62emu

#endif	// __C62EMU_IINPUT_H__

