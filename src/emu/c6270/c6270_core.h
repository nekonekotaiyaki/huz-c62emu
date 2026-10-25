//--------------------------------------------------------------------------------------------------
// File		: c6270_core.h
// Desc		: 7UP コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_CORE_H__
#define	__C62EMU_C6270_CORE_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/isuprasterizer.h"
#include "c6270_reg.h"
#include "c6270_bus.h"

namespace c62emu {
namespace c6270 {

class Core : public IVideoDevice {
public:
	Core(ISupRasterizer *r);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	virtual void onDotClock(u32 cycles) override;
	virtual void kickVideo() override;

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
	void OnRaster(u32 lineDots, u32 cycles);
	void OnVsync();
	void DmaCopy();
	void CheckSpriteStatus(s32 ypos);
	void FetchSpriteLine(u8 *buff, s32 *width, const u16 *sat, s32 ypos);

	ISupRasterizer	*mRasterizer;
	Register	*mReg;
	Bus			*mBus;

	// 内部カウンタ 
	u32	mDot;
	s32	mRaster;

	// ラッチ 
	u16	mVdw;
	u8	mSpriteMode;
	bool mIsBurst;

};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_CORE_H__

