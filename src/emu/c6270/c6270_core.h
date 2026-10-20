//--------------------------------------------------------------------------------------------------
// File		: c6270_core.h
// Desc		: 7UP コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_CORE_H__
#define	__C62EMU_C6270_CORE_H__

#include "common/types.h"
#include "interface/ivdc.h"
#include "interface/isuprasterizer.h"
#include "c6270_reg.h"
#include "c6270_bus.h"

namespace c62emu {
namespace c6270 {

class Core : public IVdc {
public:
	Core(ISupRasterizer *r);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	virtual void onVsync() override;
	virtual void onHsync(s32 raster) override;

	// IVdc
	virtual void output() override;

	// CPUバスからのアクセス 
	inline void writeAR(u8 no) {
		mReg->writeAddressReg(no);
	}
	inline void writeDR(u16 data) {
		WriteReg(data);
	}
	inline u16 readDR() {
		return (ReadReg());
	}


private:
	void WriteReg(u16 data);
	u16 ReadReg();
	void ReadVRAM();
	void WriteVRAM();

	ISupRasterizer	*mRasterizer;
	Register	*mReg;
	Bus			*mBus;
	s32	mRaster;
};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_CORE_H__

