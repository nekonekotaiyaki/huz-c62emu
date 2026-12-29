//--------------------------------------------------------------------------------------------------
// File		: c6230_linein.h
// Desc		: SOUNDBOX ラインイン 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_LINEIN_H__
#define	__C62EMU_C6230_LINEIN_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/icdaudio.h"
#include "c6230_isource.h"
#include "c6230_reg.h"

#define	C6230_LINEIN_MAX_FRAMES		(1024)

namespace c62emu {
namespace c6230 {

class LineIn : public IDevice, public ISource, public ICdAudioOut {
public:
	LineIn(Register *r);
	virtual ~LineIn();

	// IDevice
	virtual void reset() override;
	virtual void process() override { }

	// ICdAudioOut（44.1kHz。あふれた分は捨てる）
	virtual void writeCdAudio(const s16 *stereo, u32 frames) override;

	// ISource
	virtual const s32 *frames() override {
		return (mFrames);
	}
	virtual u32 frameCount() override {
		return (mFrameCount);
	}
	virtual void clearFrames() override {
		mFrameCount = 0;
	}

	// 音が来ていないときに、ボリュームの変化を終わらせる 
	void settleVolume();

private:
	void LatchVolume();
	void SlideVolume(s32 ch);

	// PCM 入力ボリューム（R15、R16）。L=0、R=1 
	struct VOLUME {
		u8	reg;		// 最後に見たレジスタ値 
		s32	level;		// いまの音量（0-1023） 
		s32	target;		// 向かっている音量 
		s32	time;		// 次のステップのために溜めた時間（1/100us） 
	};

	Register	*mReg;		// 破棄しない 
	VOLUME	mVolume[2];
	s32	mFrames[C6230_LINEIN_MAX_FRAMES * 2];
	u32	mFrameCount;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_LINEIN_H__

