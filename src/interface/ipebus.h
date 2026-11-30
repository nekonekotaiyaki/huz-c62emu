//--------------------------------------------------------------------------------------------------
// File		: ipebus.h
// Desc		: AURORA PEバス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPEBUS_H__
#define	__C62EMU_IPEBUS_H__

#include "common/types.h"

namespace c62emu {

class IPEBus {
public:
	IPEBus() { }
	virtual ~IPEBus() { }
	virtual u16 icMask() = 0;
	virtual u16 flashIc() = 0;
	virtual u16 clearZ() = 0;
	virtual u16 clearColor() = 0;
	virtual u16 clearMask() = 0;
	virtual u16 control() = 0;
	virtual u16 mask() = 0;
	virtual u16 target() = 0;
	virtual u16 textureSelect() = 0;	// PE texture select register（TXTSEL）
	virtual void consumeClocks(u32 clocks) = 0;
};

}	// c62emu

#endif	//__C62EMU_IPEBUS_H__

