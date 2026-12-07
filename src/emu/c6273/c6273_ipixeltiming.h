//--------------------------------------------------------------------------------------------------
// File		: c6273_ipixeltiming.h
// Desc		: クロック駆動向けサイクル 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_IPIXELTIMING_H__
#define	__C62EMU_C6273_IPIXELTIMING_H__

#include "common/types.h"

namespace c62emu {
namespace c6273 {

class IPixelTiming {
public:
	IPixelTiming() { }
	virtual ~IPixelTiming() { }
	virtual u32 clocksPerPixel(bool textured) = 0;
};

}	// c6273
}	// c62emu

#endif	//__C62EMU_C6273_IPIXELTIMING_H__

