//--------------------------------------------------------------------------------------------------
// File		: c6270_bus.h
// Desc		: 7UP バス  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_BUS_H__
#define	__C62EMU_C6270_BUS_H__

#include "common/types.h"

namespace c62emu {
namespace c6270 {

class Bus {
public:
	Bus();
	virtual ~Bus();

	inline void writeRAM(u16 addr, u16 data) {
		mRAM[addr] = data;
	}
	inline u16 readRAM(u16 addr) {
		return (mRAM[addr]);
	}

private:
	u16	mRAM[65536];

};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_BUS_H__

