//--------------------------------------------------------------------------------------------------
// File		: sb_mixer.h
// Desc		: SOUNDBOX オーディオミキサー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SB_MIXER_H__
#define	__C62EMU_SB_MIXER_H__

#include "common/types.h"
#include "interface/isoundbox.h"
#include <atomic>

// libsamplerate（samplerate.hはcpp側でインクルードする）
struct SRC_STATE_tag;

namespace c62emu {

class SbMixer : public ISoundBox {
public:
	SbMixer();
	virtual ~SbMixer();

	virtual void write(const s16 *stream, s32 numSamples) override;	
	virtual void read(s16 *stream, s32 numSamples) override;	

	// リングの残量 
	inline u32 fillFrames() {
		u32 w = mWritePos.load(std::memory_order_acquire);
		u32 r = mReadPos.load(std::memory_order_acquire);
		return (w - r);
	}

#ifdef C62EMU_DEBUG
	inline u32 overruns() {
		return (mOverruns.load(std::memory_order_relaxed));
	}
	inline u32 underruns() {
		return (mUnderruns.load(std::memory_order_relaxed));
	}
#endif
private:
	enum {
		RING_FRAMES = 8192,				// 2のべき乗 
		RING_MASK	= RING_FRAMES - 1,
		MAX_OUT		= 2048,				// 1下位のリサンプルで処理する最大出力フレーム 
	};

	// read() の部品 
	void SendToAudioOut(s16 *stream, s32 numFrames);
	bool IsBufferReady(u32 avail);
	void UpdateRatio(u32 avail);
	u32 CalcNeedFrames(s32 numFrames, u32 avail);
	void LoadInput(u32 readPos, u32 frames);
	s32 Resample(u32 inFrames, s32 outFrames, u32 *used);
	void ConvertOutput(s16 *stream, s32 frames);
	void FillMissingFrames(s16 *stream, s32 gen, s32 numFrames);
	
	// リングバッファ 
	s16	mRing[RING_FRAMES * 2];
	std::atomic<u32>	mWritePos;
	std::atomic<u32>	mReadPos;

	// リサンプラ 
	SRC_STATE_tag	*mSrc;
	double	mRatio;		// 現在の出力/入力比 
	bool	mPrimed;	// 目標残量まで溜まったか 
	s16		mLastL;
	s16		mLastR;
	float	mIn[MAX_OUT * 2];
	float	mOut[MAX_OUT * 2];

#ifdef C62EMU_DEBUG
	std::atomic<u32>	mOverruns;
	std::atomic<u32>	mUnderruns;
#endif
};

// アクセス関数 
SbMixer *CreateSbMixer();

}	// c62emu

#endif	// __C62EMU_SB_MIXER_H__
		
