//--------------------------------------------------------------------------------------------------
// File		: c6230_psg.h
// Desc		: SOUNDBOX PSG コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_PSG_H__
#define	__C62EMU_C6230_PSG_H__

#include "common/types.h"
#include "interface/iclock.h"
#include "c6230_isource.h"
#include "c6230_reg.h"
#include "c6230_psg_chan.h"
#include "c6230_psg_lfo.h"


namespace c62emu {
namespace c6230 {

class Psg : public ISource, public IClock {
public:
	Psg(Register *r);
	virtual ~Psg();
	void writeReg(u8 no, u8 value);

	// IClock(7.16MHz)
	virtual void onClock(u32 cycles) override;

	// ISource
	// チャンネルをミックスしたステレオバッファ 
	virtual const s32 *frames() override {
		return (mFrames);
	}
	virtual u32 frameCount() override {
		return (mFrameCount);
	}
	virtual void clearFrames() override {
		mFrameCount = 0;
	}


private:
	enum {
		NUM_CHANNELS	= 6,
		MAX_SLOTS		= 8,	// CHSELが3bitなので 
		MAX_FRAMES		= 2048,
	};

	void MixFrame();
	s32 ApplyGain(s32 sample, u8 mal, u8 pan, u8 al);

	Register	*mReg;
	PsgChannel	*mChannels[MAX_SLOTS];
	PsgLfo		*mLfo;
	u64	mSampleAcc;					// クロック*出力レートの累積。7.16MHz分溜まる毎に1フレーム 
	u64	mStepAcc;					// 1フレームあたりのクロック数（約162.3）の端数 
	s32	mGainTable[96];				// 1.5dB単位の減衰量→ゲイン(Q14)
	s32	mFrames[MAX_FRAMES * 2];
	u32	mFrameCount;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_PSG_H__

