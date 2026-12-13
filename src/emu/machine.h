//--------------------------------------------------------------------------------------------------
// File		: machine.h
// Desc		: エミュレータ本体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_MACHINE_H__
#define	__C62EMU_MACHINE_H__

#include "common/types.h"
#include "interface/iinput.h"
#include "interface/ivce.h"
#include "interface/ivdcselector.h"
#include "interface/irasterizer.h"
#include "interface/isoundbox.h"
#include "c6261/c6261_core.h"
#include "c6270/c6270_core.h"
#include "c6271/c6271_core.h"
#include "c6272/c6272_core.h"
#include "c6273/c6273_core.h"
#include "c6230/c6230_core.h"

namespace c62emu {

class Machine {
public:
	Machine(
		IVce *vce,
		IVdcSelector *vdcsel,
		IRasterizer *supa,
		IRasterizer *supb,
		IRasterizer *aur,
		IRasterizer *king,
		IRasterizer *rain,
		ISoundBox *sb,
		IInput *mInput);
	virtual ~Machine();

	void reset();
	void run();

private:
	c6261::Core	*mNT;
	c6270::Core	*mSUP[2];
	c6271::Core	*mRAINBOW;
	c6272::Core	*mKING;
	c6273::Core	*mAURORA;
	c6230::Core	*mSB;

	// 破棄しない 
	IInput		*mInput;
};

}	// c62emu

#endif	// __C62EMU_MACHINE_H__

