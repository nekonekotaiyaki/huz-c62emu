//--------------------------------------------------------------------------------------------------
// File		: c6272_core.h
// Desc		: KING コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_CORE_H__
#define	__C62EMU_C6272_CORE_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ikbusreceiver.h"
#include "c6272_reg.h"
#include "c6272_kbus.h"

namespace c62emu {
namespace c6272 {

class Core : public IVideoDevice {
public:
	Core(IKbusReceiver *kr, IKbusReceiver *ks);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// IVideoDevice
	virtual void onVsync() override;
	virtual void onHsync(s32 raster) override;

private:
	Register		*mReg;
	Kbus			*mBus;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_CORE_H__
