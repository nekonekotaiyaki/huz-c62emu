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

#define	C6230_LINEIN_MAX_FRAMES		(1024)

namespace c62emu {
namespace c6230 {

class LineIn : public IDevice, public ISource, public ICdAudioOut {
public:
	LineIn();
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

private:
	s32	mFrames[C6230_LINEIN_MAX_FRAMES * 2];
	u32	mFrameCount;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_LINEIN_H__

