//--------------------------------------------------------------------------------------------------
// File		: c6230_psg.h
// Desc		: SOUNDBOX PSG LFO（ch1,ch2間の周波数変調）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_PSG_LFO_H__
#define	__C62EMU_C6230_PSG_LFO_H__

#include "common/types.h"
#include "c6230_reg.h"

// LFOコントロールレジスタ 
#define	C6230_PSG_R9_CTL_MASK		(0x03)		// bit0-1: LF CTL 
#define	C6230_PSG_R9_CTL_OFF		(0x00)		// 無効 
#define	C6230_PSG_R9_CTL_BOTH		(0x01)		// 加算・減算（波形データの符号ビットに従う） 
#define	C6230_PSG_R9_CTL_ADD_ONLY	(0x02)		// 加算のみ 
#define	C6230_PSG_R9_CTL_SUB_ONLY	(0x03)		// 減算のみ 
#define	C6230_PSG_R9_TRG			(1 << 7)	// bit7: LF TRG


namespace c62emu {
namespace c6230 {

class PsgLfo {
public:
	PsgLfo(Register *r);
	virtual ~PsgLfo();

	void process(u32 cycles, u32 f2);
	void clearStatus();
	s32 modulateDelta(u8 wave);
	bool enabled();

	inline u8 waveAddr() {
		return (mWaveAddr);
	}

private:
	Register	*mReg;
	u8	mWaveAddr;
	u32	mPhaseAccum;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_PSG_LFO_H__

