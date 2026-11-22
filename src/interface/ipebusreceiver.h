//--------------------------------------------------------------------------------------------------
// File		: ipebusreceiver.h
// Desc		: AURORA PEバスレシーバー  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPEBUS_RECEIVER_H__
#define	__C62EMU_IPEBUS_RECEIVER_H__

#include "common/types.h"

namespace c62emu {

class IPEBusReceiver {
public:
	IPEBusReceiver() { }
	virtual ~IPEBusReceiver() { }
	virtual void onFrameControl(u16 value) = 0;
	virtual void onWriteMask(u16 value) = 0;
};

}	// c62emu

#endif	//__C62EMU_IPEBUS_RECEIVER_H__

