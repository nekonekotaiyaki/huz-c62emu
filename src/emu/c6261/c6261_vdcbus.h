//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcbus.h
// Desc		: VDCバス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_VDCBUS_H__
#define	__C62EMU_C6261_VDCBUS_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include <vector>

#define	C62EMU_VDC_DCLK_MODE_5MHz	(0)		// 約5.37MHz
#define	C62EMU_VDC_DCLK_MODE_7MHz	(1)		// 約7.16MHz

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
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override { }

	inline void attachVdc(IVideoDevice *vdc) {
		mDevices.push_back(vdc);
	}
	inline IVideoDevice *get(s32 index) {
		return (mDevices[index]);
	}

protected:
	std::vector<IVideoDevice*>	mDevices;
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_VDCBUS_H__

