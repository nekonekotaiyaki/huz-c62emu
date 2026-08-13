//--------------------------------------------------------------------------------------------------
// File		: machine.h
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_MACHINE_H__
#define	__C62EMU_MACHINE_H__

#include "common/types.h"
#include "interface/iinput.h"

namespace c62emu {

class Machine {
public:
	Machine(IInput *mInput);
	virtual ~Machine();

	void run();

private:
	IInput	*mInput;	// 破棄しない 
};

}	// c62emu

#endif	// __C62EMU_MACHINE_H__

