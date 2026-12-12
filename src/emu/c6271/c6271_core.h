//--------------------------------------------------------------------------------------------------
// File		: c6271_core.h
// Desc		: RAINBOW コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6271_CORE_H__
#define	__C62EMU_C6271_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "c6271_reg.h"

namespace c62emu {
namespace c6271 {

class Core : public IDevice {
public:
	Core();
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

private:
	Register		*mReg;
};


}	// c6271
}	// c62emu

#endif	// __C62EMU_C6271_CORE_H__

