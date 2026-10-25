//--------------------------------------------------------------------------------------------------
// File		: c6261_supbus.h
// Desc		: c6270バス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_SUPBUS_H__
#define	__C62EMU_C6261_SUPBUS_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "c6261_vdcbus.h"

namespace c62emu {
namespace c6261 {

class SupBus : public VdcBus {
public:
	SupBus(IVideoDevice *a, IVideoDevice *b);
	virtual ~SupBus();

	inline IVideoDevice *supA() {
		return (get(0));
	}
	inline IVideoDevice *supB() {
		return (get(1));
	}
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_SUPBUS_H__

