//--------------------------------------------------------------------------------------------------
// File		: c6230_adp.h
// Desc		: SOUNDBOX ADPCM
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_ADP_H__
#define	__C62EMU_C6230_ADP_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/ikbusreceiver.h"
#include "c6230_reg.h"
#include "c6230_adp_chan.h"

namespace c62emu {
namespace c6230 {

class Adpcm : public IKbusReceiver {
public:
	Adpcm(Register *r);
	virtual ~Adpcm();
	void reset();

	// IKbusReceiver
	virtual void onTick(IKbus *kbus) override;

	// チャンネルをミックスしたステレオバッファ 
	inline const s32 *frames() {
		return (mFrames);
	}
	inline u32 frameCount() {
		return (mFrameCount);
	}
	inline void clearFrames() {
		mFrameCount = 0;
	}
	
	// ADPCMカウンター 
	inline u64 cycles() {
		return (mCycles);
	}

	// リセット 
	inline void resetChannel(u8 chan) {
		mChannel[chan]->reset();
	}
	
	// ボリューム設定 
	inline void setChannelVolumeL(u8 chan, u8 value) {
		mChannel[chan]->setVolumeL(value);
	}
	inline void setChannelVolumeR(u8 chan, u8 value) {
		mChannel[chan]->setVolumeR(value);
	}

private:
	AdpChannel	*mChannel[2];
	Register	*mReg;
	s32	mVolumeTable[64];	// 6bit値→ゲイン(Q14) 
	s32	mFrames[1024 * 2];	// 263*2ぶんのデータを余裕で溜められるサイズ 
	u32	mFrameCount;
	u64	mCycles;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_ADP_H__

