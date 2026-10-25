//--------------------------------------------------------------------------------------------------
// File		: ivideodevice.h
// Desc		: ビデオデバイス基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IVIDEO_DEVICE_H__
#define	__C62EMU_IVIDEO_DEVICE_H__

#include "common/types.h"
#include "idevice.h"

namespace c62emu {

class IVideoDevice : public IDevice {
public:
	IVideoDevice() { }
	virtual ~IVideoDevice() { }
	virtual void onDotClock(u32 cycles) = 0;
	virtual void kickVideo() = 0;
};

}	// c62emu

#endif	// __C62EMU_IVIDEO_DEVICE_H__

