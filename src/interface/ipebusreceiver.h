//--------------------------------------------------------------------------------------------------
// File		: ipebusreceiver.h
// Desc		: PE側の導線。PEがメモリコントローラに頼む口
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPEBUS_RECEIVER_H__
#define	__C62EMU_IPEBUS_RECEIVER_H__

#include "common/types.h"

namespace c62emu {

class IPEBusReceiver {
public:
	IPEBusReceiver() { }
	virtual ~IPEBusReceiver() { }
	virtual void onFrameControl(u16 value) = 0;	// PE frame control registerが書かれた
};

}	// c62emu

#endif	//__C62EMU_IPEBUS_RECEIVER_H__

