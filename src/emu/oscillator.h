//--------------------------------------------------------------------------------------------------
// File		: oscillator.h
// Desc		: マスタークロック発振器（42.95MHz）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_OSCILLATOR_H__
#define	__C62EMU_OSCILLATOR_H__

#include "common/types.h"
#include "interface/iclock.h"
#include <vector>

// マスタークロック(42.95MHz)単位 
#define	C62EMU_MCLK_H_ACTIVE	(2262)	// 42.95MHz で 1 ライン(63.556us)
#define	C62EMU_MCLK_H_BLANK		(468)
#define	C62EMU_MCLK_V_BLANK		(24570)	// 9H分 

namespace c62emu {

class Oscillator {
public:
	Oscillator();
	virtual ~Oscillator();

	void attach(IClock *dev, u32 divisor);
	void reset();
	void advance(u32 cycles);

private:
	struct ENTRY {
		IClock *dev;
		u32	divisor;
		u32	acc;
	};
	std::vector<ENTRY> mEntries;
};

}	// c62emu

#endif	// __C62EMU_OSCILLATOR_H__

