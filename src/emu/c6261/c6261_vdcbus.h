//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcbus.h
// Desc		: VDCバス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_VDCBUS_H__
#define	__C62EMU_C6261_VDCBUS_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ivdc.h"
#include <vector>

namespace c62emu {
namespace c6261 {

class VdcBus : public IVideoDevice {
public:
	VdcBus();
	virtual ~VdcBus();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// IVideoDevice
	virtual void onVsync() override;
	virtual void onHsync(s32 raster) override;

	inline void attachVdc(IVdc *vdc) {
		mDevices.push_back(vdc);
	}
	inline IVdc *get(s32 index) {
		return (mDevices[index]);
	}

protected:
	std::vector<IVdc*>	mDevices;
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_VDCBUS_H__

