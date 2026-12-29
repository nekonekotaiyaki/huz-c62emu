//--------------------------------------------------------------------------------------------------
// File		: c6261_vdcbusel.h
// Desc		: New鉄 VDバスセレクター  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_VDCBUSSEL_H__
#define	__C62EMU_C6261_VDCBUSSEL_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ivdcselector.h"
#include "interface/iauroraselect.h"
#include "c6261_supbus.h"
#include "c6261_aurbus.h"

namespace c62emu {
namespace c6261 {

class VdcBusSelector : public IVideoDevice {
public:
	VdcBusSelector(
		IVideoDevice *supa,
		IVideoDevice *supb,
		IVideoDevice *aur,
		IAuroraSelect *aurSel,
		IVdcSelector *selector);
	virtual ~VdcBusSelector();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override;

private:
	SupBus	*mSupBus;
	AurBus	*mAurBus;
	IAuroraSelect	*mAurSel;
	IVdcSelector	*mSelector;
	bool			mUse7MHz;	// 今のドットクロックが7MHzか 
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_VDCBUSSEL_H__

