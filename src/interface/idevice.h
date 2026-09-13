//--------------------------------------------------------------------------------------------------
// File		: idevice.h
// Desc		: デバイス基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IDEVICE_H__
#define	__C62EMU_IDEVICE_H__

#include "common/types.h"

namespace c62emu {

class IDevice {
public:
	IDevice() { }
	virtual ~IDevice() { }
	virtual void reset () = 0;
	virtual void process() = 0;
};

}	// c62emu

#endif	//__C62EMU_IDEVICE_H__

