//--------------------------------------------------------------------------------------------------
// File		: c6261_supbus.h
// Desc		: c6270バス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_SUPBUS_H__
#define	__C62EMU_C6261_SUPBUS_H__

#include "common/types.h"
#include "interface/ivdc.h"
#include "c6261_vdcbus.h"

namespace c62emu {
namespace c6261 {

class SupBus : public VdcBus {
public:
	SupBus(IVdc *a, IVdc *b);
	virtual ~SupBus();

	inline IVdc *supA() {
		return (get(0));
	}
	inline IVdc *supB() {
		return (get(1));
	}
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_SUPBUS_H__

