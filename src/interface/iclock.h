//--------------------------------------------------------------------------------------------------
// File		: iclock.h
// Desc		: クロック駆動向けサイクル 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICLOCK_H__
#define	__C62EMU_ICLOCK_H__

#include "common/types.h"

namespace c62emu {

class IClock {
public:
	IClock() { }
	virtual ~IClock() { }
	virtual void onClock(u32 cycles) = 0;
};

}	// c62emu

#endif	//__C62EMU_ICLOCK_H__

