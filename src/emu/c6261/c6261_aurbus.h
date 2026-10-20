//--------------------------------------------------------------------------------------------------
// File		: c6261_aurbus.h
// Desc		: c6273バス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_AURBUS_H__
#define	__C62EMU_C6261_AURBUS_H__

#include "common/types.h"
#include "interface/ivdc.h"
#include "c6261_vdcbus.h"

namespace c62emu {
namespace c6261 {

class AurBus : public VdcBus {
public:
	AurBus(IVdc *vdc);
	virtual ~AurBus();

	inline IVdc *aur() {
		return (get(0));
	}
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_AURBUS_H__

