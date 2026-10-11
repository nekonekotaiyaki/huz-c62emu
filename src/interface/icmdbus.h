//--------------------------------------------------------------------------------------------------
// File		: icmdbus.h
// Desc		: コマンドパケット用バス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICMDBUS_H__
#define	__C62EMU_ICMDBUS_H__

#include "common/types.h"

namespace c62emu {

class ICmdBus {
public:
	ICmdBus() { }
	virtual ~ICmdBus() { }
	virtual void onResult(u8 no, u16 data) = 0;
	virtual void onError() = 0;
	virtual void onIrqRequest(u16 kind) = 0;
	virtual void onCost(u32 clocks) = 0;
};

}	// c62emu

#endif	// __C62EMU_ICMDBUS_H__


