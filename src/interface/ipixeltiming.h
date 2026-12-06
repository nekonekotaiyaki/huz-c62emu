//--------------------------------------------------------------------------------------------------
// File		: iclock.h
// Desc		: クロック駆動向けサイクル 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPIXEL_TIMING_H__
#define	__C62EMU_IPIXEL_TIMING_H__

#include "common/types.h"

namespace c62emu {

class IPixelTiming {
public:
	IPixelTiming() { }
	virtual ~IPixelTiming() { }
	virtual u32 clocksPerPixel(bool textured) = 0;
};

}	// c62emu

#endif	//__C62EMU_IPIXEL_TIMING_H__

