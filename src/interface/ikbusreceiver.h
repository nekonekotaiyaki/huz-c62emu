//--------------------------------------------------------------------------------------------------
// File		: ikbusreceiver.h
// Desc		: K-BUS レシーバー インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IKBUS_RECEIVER_H__
#define	__C62EMU_IKBUS_RECEIVER_H__

#include "common/types.h"
#include "ikbus.h"

namespace c62emu {

class IKbusReceiver {
public:
	IKbusReceiver() { }
	virtual ~IKbusReceiver() { }
	virtual void onTick(IKbus *kbus) = 0;
};


}	// c62emu

#endif	// __C62EMU_IKBUS_RECEIVER_H__
		
