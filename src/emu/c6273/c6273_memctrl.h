//--------------------------------------------------------------------------------------------------
// File		: c6273_memctrl.h
// Desc		: AURORA メモリコントローラー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_MEMCTRL_H__
#define	__C62EMU_C6273_MEMCTRL_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/iaurrasterizer.h"
#include "interface/ipebus.h"
#include "interface/ipebusreceiver.h"

namespace c62emu {
namespace c6273 {

class MemoryController : public IDevice, public IPEBusReceiver {
public:
	MemoryController(IAurRasterizer *r);
	virtual ~MemoryController();

	bool isWideMode();
	void onFrameSync(u16 dpctl, s32 shiftY);
	void onVblankStart(u16 dpctl, s32 shiftY);
	void onHblank(u16 dpctl, s32 shiftY);

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IPEBusReceiver
	virtual void onFrameControl(u16 value) override;
	virtual void onWriteMask(u16 value) override;

	inline void attachPE(IPEBus *pe) {
		mPE = pe;
	}

private:
	void Swap(u16 dpctl, s32 shiftY, u16 frameControl);

	IAurRasterizer	*mRasterizer;
	IPEBus	*mPE;
	u16		mFrameControl;	// PE frame control register
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_MEMCTRL_H__

