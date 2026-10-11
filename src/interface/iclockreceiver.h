//--------------------------------------------------------------------------------------------------
// File		: iclockreceiver.h
// Desc		: クロックを受け取るインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICLOCK_RECEIVER_H__
#define	__C62EMU_ICLOCK_RECEIVER_H__

#include "common/types.h"

namespace c62emu {

class IClockReceiver {
public:
	IClockReceiver() { }
	virtual ~IClockReceiver() { }
	virtual void onReceiveClock(u32 cycles) = 0;
};

}	// c62emu

#endif	//__C62EMU_ICLOCK_RECEIVER_H__

