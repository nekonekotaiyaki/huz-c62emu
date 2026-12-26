//--------------------------------------------------------------------------------------------------
// File		: c6272_kbus.h
// Desc		: KING K-BUSコア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_KBUS_H__
#define	__C62EMU_C6272_KBUS_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/ikbusreceiver.h"
#include "interface/iscsitarget.h"
#include "c6272_reg.h"
#include "c6272_ks.h"
#include "c6272_kr.h"
#include "c6272_scsibus.h"
#include "c6272_scsi.h"

namespace c62emu {
namespace c6272 {

class Kbus : public IDevice {
public:
	Kbus(Register *r, IKbusReceiver *kr, IKbusReceiver *ks);
	virtual ~Kbus();
	
	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// SCSI（イニシエータ。バスは Kbus が持つ）
	inline Scsi *scsi() {
		return (mScsi);
	}

	// SCSIレジスタアクセス 
	inline void writeScsiRegL(u8 ar, u16 data) {
		mScsi->writeRegL(ar, data);
	}
	inline void writeScsiRegH(u8 ar, u16 data) {
		mScsi->writeRegH(ar, data);
	}
	inline u16 readScsiRegL(u8 ar) {
		return (mScsi->readRegL(ar));
	}
	inline u16 readScsiRegH(u8 ar) {
		return (mScsi->readRegH(ar));
	}

	// KS再生モード（REG.50）の書き込みを知らせる 
	inline void onWriteKsMode(u16 mode) {
		mKS->onWriteMode(mode);
	}

	// SCSI バスにターゲットを挿す。ID が使用済みなら false 
	inline bool attachScsi(IScsiTarget *t) {
		return (mScsiBus->attach(t));
	}

	// KRAM
	inline void write(u8 page, u32 kaddr, u16 data) {
		mRAM->write(page, kaddr, data);
	}
	inline u16 read(u8 page, u32 kaddr) {
		return (mRAM->read(page, kaddr));
	}

private:
	class Kram {
	public:
		Kram();
		virtual ~Kram();
		void write(u8 page, u32 kaddr, u16 data);
		u16 read(u8 page, u32 addr);
	private:
		struct {
			u16 page[2][128 * 1024];
		} mBank[2];
	} *mRAM;
	KR	*mKR;
	KS	*mKS;
	ScsiBus	*mScsiBus;
	Scsi	*mScsi;
	Register	*mReg;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_KBUS_H__

