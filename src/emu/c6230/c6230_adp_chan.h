//--------------------------------------------------------------------------------------------------
// File		: c6230_adp_chan.h
// Desc		: SOUNDBOX ADPCMチャンネル 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_ADP_CHAN_H__
#define	__C62EMU_C6230_ADP_CHAN_H__

#include "common/types.h"

namespace c62emu {
namespace c6230 {

class AdpChannel {
public:
	AdpChannel();
	virtual ~AdpChannel();
	void reset();
	void process(bool kick, u16 input, s16 *out);

	inline void setDiv(u8 div) {
		mDiv = div;
	}
	inline void setReset(bool reset) {
		mInReset = reset;
	}
	inline void setInterp(bool enable) {
		mInterp = enable;
	}
	inline void setVolumeL(u8 value) {
		mVolL = value;
	}
	inline void setVolumeR(u8 value) {
		mVolR = value;
	}

	inline u8 volumeL() {
		return (mVolL);
	}
	inline u8 volumeR() {
		return (mVolR);
	}
	inline s16 *outputs() {
		return (&mOutputs[0]);
	}

private:
	void Decode(u16 input);
	void Step(s16 *out);
	s16 DecodeInternal(u8 adp_val);

	// デコーダ状態 
	s32	mPcmVal;
	s32	mScaleVal;
	s32	mScaleLv;

	s16	mOutputs[4];	// 直近にデコードした4サンプル 
	s32	mBase[4];		// 各サンプルの開始PCM 
	s32	mDelta[4];		// 各サンプルの移動量d(n)
	s32	mLast;			// 最後のPCM（ホールド値） 
	s32	mPhase;			// 直近でコードからのonTick数 

	// CR設定値 
	u8		mDiv;		// 0=32kHz,1=16kHz,2=8kHz,3=4kHz
	bool	mInterp;	// 真なら補間あり 
	bool	mInReset;	// リセット状態かどうか 
	
	// ボリューム 
	u8	mVolL;
	u8	mVolR;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_ADP_CHAN_H__

