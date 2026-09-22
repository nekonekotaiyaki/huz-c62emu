//--------------------------------------------------------------------------------------------------
// File		: c6272_kbus.h
// Desc		: KING K-BUSコア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_KBUS_H__
#define	__C62EMU_C6272_KBUS_H__

#include "common/types.h"
#include "interface/ikbusreceiver.h"
#include "c6272_reg.h"
#include "c6272_ks.h"
#include "c6272_kr.h"

namespace c62emu {
namespace c6272 {

class Kbus {
public:
	Kbus(Register *r, IKbusReceiver *kr, IKbusReceiver *ks);
	virtual ~Kbus();
	void tick();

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
	Register	*mReg;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_KBUS_H__

