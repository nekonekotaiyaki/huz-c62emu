//--------------------------------------------------------------------------------------------------
// File		: c6261_pltt.h
// Desc		: New鉄観音 パレット 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6261_PLTT_H__
#define	__C62EMU_C6261_PLTT_H__

#include "common/types.h"

namespace c62emu {
namespace c6261 {

class Palette {
public:
	Palette() { }
	virtual ~Palette() { }

	inline void clear() {
		for (s32 i = 0; i < 512; i++) {
			mRAM[i] = 0;
		}
	}

	inline void write(u16 index, u16 data) {
		mRAM[index] = data;
	}
	inline u16 read(u16 index) {
		return (mRAM[index]);
	}

	inline u16 *get() {
		return (&mRAM[0]);
	}

private:
	u16	mRAM[512];
};

}	// c6261
}	// c62emu

#endif	// __C62EMU_C6261_PLTT_H__
