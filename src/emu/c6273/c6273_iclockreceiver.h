//--------------------------------------------------------------------------------------------------
// File		: c6273_iclockreceiver.h
// Desc		: クロックを受け取るインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_ICLOCKRECEIVER_H__
#define	__C62EMU_C6273_ICLOCKRECEIVER_H__

#include "common/types.h"

namespace c62emu {
namespace c6273 {

class IClockReceiver {
public:
	IClockReceiver() { }
	virtual ~IClockReceiver() { }
	virtual void onReceiveClock(u32 cycles) = 0;
};

}	// c6273
}	// c62emu

#endif	//__C62EMU_C6273_ICLOCKRECEIVER_H__

