//--------------------------------------------------------------------------------------------------
// File		: c6272_core.h
// Desc		: KING コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_CORE_H__
#define	__C62EMU_C6272_CORE_H__

#include "common/types.h"
#include "interface/ivideodevice.h"
#include "interface/ikbusreceiver.h"
#include "interface/iscsitarget.h"
#include "interface/ikingrasterizer.h"
#include "c6272_reg.h"
#include "c6272_kbus.h"
#include "c6272_bg.h"

namespace c62emu {
namespace c6272 {

class Core : public IVideoDevice {
public:
	Core(IKingRasterizer *r, IKbusReceiver *kr, IKbusReceiver *ks);

	virtual ~Core();

	// SCSI のコネクタ。ターゲット（CD-ROM ドライブなど）を挿す。ID が使用済みなら false 
	bool attachScsi(IScsiTarget *target);


	// CPUからのアクセス 
	inline void writeAR(u16 addr) {
		mReg->writeAddressReg(addr);
	}
	inline void writeDRL(u16 data) {
		WriteRegL(data);
	}
	inline void writeDRH(u16 data) {
		WriteRegH(data);
	}
	inline u16 readDRL() {
		return (ReadRegL());
	}
	inline u16 readDRH() {
		return (ReadRegH());
	}

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// IVideoDevice
	virtual void onDotClock(u32 cycles) override;
	virtual void onHsync() override;
	virtual void onVsync() override;
	virtual void kickVideo() override;

private:
	void WriteRegL(u16 data);
	void WriteRegH(u16 data);
	u16 ReadRegL();
	u16 ReadRegH();

	// REG.00-0B のうち、このクラスが受け持つレジスタか。REG.08（サブコード）は含まない 
	inline bool IsScsiReg(u8 reg) {
		return ((reg <= C6272_REG_SCSI_DMACR) && (reg != C6272_REG_SCSI_SUBCTRL));
	}

	IKingRasterizer	*mRasterizer;
	Register	*mReg;
	Kbus		*mBus;
	Bg			*mBg;
	u32	mDot;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_CORE_H__
