//--------------------------------------------------------------------------------------------------
// File		: machine.h
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_MACHINE_H__
#define	__C62EMU_MACHINE_H__

#include "common/types.h"
#include "interface/iinput.h"
#include "interface/ivce.h"
#include "interface/isoundbox.h"
#include "c6261/c6261_core.h"
#include "c6272/c6272_core.h"
#include "c6230/c6230_core.h"

namespace c62emu {

class Machine {
public:
	Machine(IVce *vce, ISoundBox *sb, IInput *mInput);
	virtual ~Machine();

	void reset();
	void run();

private:
	c6261::Core	*mNT;
	c6272::Core	*mKING;
	c6230::Core	*mSB;

	// 破棄しない 
	IInput		*mInput;
};

}	// c62emu

#endif	// __C62EMU_MACHINE_H__

