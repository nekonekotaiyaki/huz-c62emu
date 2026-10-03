//--------------------------------------------------------------------------------------------------
// File		: c6230_psg_nose.h
// Desc		: SOUNDBOX PSG ノイズ発生器（ch5,6のみ搭載） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_PSG_R7_H__
#define	__C62EMU_C6230_PSG_R7_H__

#include "common/types.h"

#define	C6230_PSG_R7_FRQ_MASK	(0x1f)
#define	C6230_PSG_R7_NE			(1 << 7)

namespace c62emu {
namespace c6230 {

class PsgNoise {
public:
	PsgNoise();
	virtual ~PsgNoise();

	void process(u32 cycles);
	void writeFreq(u8 value);
	
	inline bool enabled() {
		return (mIsEnabled);
	}
	inline s16 output() {
		return (mOutput);
	}

private:

	u8	mFreq;
	u32	mLfsr;
	u32	mPhaseAccum;
	s16	mOutput;
	bool	mIsEnabled;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_PSG_R7_H__

