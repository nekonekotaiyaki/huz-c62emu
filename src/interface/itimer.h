//--------------------------------------------------------------------------------------------------
// File		: itimer.h
// Desc		: タイマーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ITIMER_H__
#define	__C62EMU_ITIMER_H__

#include "common/types.h"

namespace c62emu {

class ITimer {
public:
	ITimer() { }
	virtual ~ITimer() { }
	virtual double tick() = 0;
	virtual void sleep(u32 ms) = 0;
	virtual u64 freq() = 0;

protected:
	u64	mFreq;
	u64	mStart;
	u64	mPrev;
	double	mInvFreq;

};

}	// c62emu

#endif	// __C62EMU_ITIMER_H__
		
