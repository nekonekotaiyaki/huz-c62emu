//--------------------------------------------------------------------------------------------------
// File		: icmdbusdevice.h
// Desc		: コマンドパケット用バス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICMDBUS_DEVICE_H__
#define	__C62EMU_ICMDBUS_DEVICE_H__

#include "common/types.h"
#include "interface/idevice.h"

namespace c62emu {

class ICmdBusDevice : public IDevice {
public:
	ICmdBusDevice() { }
	virtual ~ICmdBusDevice() { }
	virtual s32 onPacket(u16 value) = 0;
};

}	// c62emu

#endif	// __C62EMU_ICMDBUS_DEVICE_H__

