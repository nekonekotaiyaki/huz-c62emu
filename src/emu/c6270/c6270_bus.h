//--------------------------------------------------------------------------------------------------
// File		: c6270_bus.h
// Desc		: 7UP バス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_BUS_H__
#define	__C62EMU_C6270_BUS_H__

#include "common/types.h"
#include "interface/idevice.h"

namespace c62emu {
namespace c6270 {

class Bus : public IDevice {
public:
	Bus();
	virtual ~Bus();
	void dmaCopy(u16 destAddr, u16 srcAddr, s32 len, bool destDir, bool srcDir);
	void dmaSATB(u16 srcAddr);

	// IDevice
	virtual void reset() override;
	virtual void process() override { };

	inline void writeRAM(u16 addr, u16 data) {
		mRAM[addr] = data;
	}
	inline u16 readRAM(u16 addr) {
		return (mRAM[addr]);
	}

	inline u16 *readSATB(u32 index) {
		return (&mSATB[4 * index]);
	}

	inline void setDmaCopyPending(bool f) {
		mDma = (mDma & ~0x1) | (f ? 0x1 : 0);
	}
	inline void setDmaSATBPending(bool f) {
		mDma = (mDma & ~0x2) | (f ? 0x2 : 0);
	}
	inline bool isPendingDmaCopy() {
		return ((mDma & 0x1) != 0);
	}
	inline bool isPendingDmaSATB() {
		return ((mDma & 0x2) != 0);
	}

private:
	u16 mSATB[4 * 64];
	u16	mRAM[65536];
	u8	mDma;
};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_BUS_H__

