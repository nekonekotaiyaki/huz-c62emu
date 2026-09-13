//--------------------------------------------------------------------------------------------------
// File		: machine.h
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_MACHINE_H__
#define	__C62EMU_MACHINE_H__

#include "common/types.h"
#include "interface/iinput.h"
#include "interface/ivce.h"
#include "c6261/c6261_core.h"

namespace c62emu {

class Machine {
public:
	Machine(IVce *vce, IInput *mInput);
	virtual ~Machine();

	void reset();
	void run();

private:
	IInput		*mInput;	// 破棄しない 
	c6261::Core	*mNT;
};

}	// c62emu

#endif	// __C62EMU_MACHINE_H__

