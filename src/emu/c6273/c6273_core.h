//--------------------------------------------------------------------------------------------------
// File		: c6273_core.h
// Desc		: AURORA コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CORE_H__
#define	__C62EMU_C6273_CORE_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "c6273_reg.h"
#include "c6273_cmdfifo.h"
#include "c6273_cmdbus.h"

namespace c62emu {
namespace c6273 {

class Core : public IVideoDevice {
public:
	Core();
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// IVideoDevice
	virtual void onVsync() override;
	virtual void onHsync(s32 raster) override;

	// CPUバスからのアクセス 
	void writeReg(u8 no, u16 data);
	u16 readReg(u8 no);


private:
	Register	*mReg;
	CmdFifo		*mCmdFifo;
	CmdBus		*mCmdBus;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CORE_H__

