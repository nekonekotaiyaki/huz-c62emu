//--------------------------------------------------------------------------------------------------
// File		: c6230_psg_chan.h
// Desc		: SOUNDBOX PSGチャンネル  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_PSG_CHAN_H__
#define	__C62EMU_C6230_PSG_CHAN_H__

#include "common/types.h"
#include "c6230_reg.h"
#include "c6230_psg_noise.h"

// チャンネルアンプレベル 
#define	C6230_PSG_R4_AL_MASK	(0x1f)
#define	C6230_PSG_R4_DDA		(1 << 6)
#define	C6230_PSG_R4_CHON		(1 << 7)


namespace c62emu {
namespace c6230 {

class PsgChannel {
public:
	PsgChannel(Register *r, bool hasNoise);
	virtual ~PsgChannel();

	void process(u32 cycles, u32 freqMod=0);
	void writeAmpLv(u8 value);
	void writeWave(u8 value);
	void writeNoise(u8 value);

	inline void setFreqL(u8 value) {
		mFreqL = value;
	}
	inline void setFreqH(u8 value) {
		mFreqH = value;
	}
	inline void setPan(u8 value) {
		mPan = value;
	}

	inline bool isOn() {
		return (mChOn);
	}
	inline u8 ampLv() {
		return (mAmpLv);
	}
	inline u8 pan() {
		return (mPan);
	}
	inline u32 freq() {
		return ((u32)(((mFreqH << 8) | (mFreqL)) & 0xfff));
	}
	inline u8 waveAt(u8 addr) {
		return (mWave[addr & 0x1f]);
	}
	inline s16 output() {
		return (mOutput);
	}

private:

	Register	*mReg;
	PsgNoise	*mNoise;
	u8	mFreqL;
	u8	mFreqH;
	u8	mAmpLv;
	u8	mPan;
	u8	mWave[32];
	bool	mDda;		// R4 bit6
	bool	mChOn;		// R4 bit7

	u8	mDdaValue;		// ダイレクトD/Aの出力値 
	u8	mWaveAddr;		// 波形レジスタ用アドレスカウンタ 
	u32	mPhaseAccum;	// 端数のみ保持する位相アキュームレータ 
	s16	mOutput;		// 出力サンプル 
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_PSG_CHAN_H__

