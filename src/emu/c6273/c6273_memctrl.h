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

namespace c62emu {
namespace c6273 {

class MemoryController : public IDevice {
public:
	MemoryController(IAurRasterizer *r);
	virtual ~MemoryController();

	bool isWideMode();
	void onFrameSync(u16 dpctrl, s32 shiftY);

	// IDevice
	virtual void reset() override { }
	virtual void process() override { }

	inline void attachPE(IPEBus *pe) {
		mPE = pe;
	}

private:
	IAurRasterizer	*mRasterizer;
	IPEBus	*mPE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_MEMCTRL_H__

