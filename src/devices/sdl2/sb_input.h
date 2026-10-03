//--------------------------------------------------------------------------------------------------
// File		: sb_input.h
// Desc		: SOUNDBOX ミキサー入力の基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SB_INPUT_H__
#define	__C62EMU_SB_INPUT_H__

#include "common/types.h"
#include "sb_input.h"
#include <atomic>

namespace c62emu {

enum {
	SB_RING_FRAMES	= 8192,					// 2のべき乗 
	SB_RING_MASK	= SB_RING_FRAMES - 1,
	SB_MAX_PULL		= 2048,					// 1回のpullで要求できる最大フレーム数 
};

class SbInput {
public:
	SbInput();
	virtual ~SbInput();

	virtual void pull(s16 *out, s32 numFrames) = 0;

	void write(const s16 *steam, s32 numFrames);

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

protected:
	bool Prime(u32 avail, u32 target);
	void Underrun();
	void Silence(s16 *out, u32 numFrames);

	// リングバッファ 
	s16	mRing[SB_RING_FRAMES * 2];
	std::atomic<u32>	mWritePos;
	std::atomic<u32>	mReadPos;

private:
	bool	mPrimed;

#ifdef C62EMU_DEBUG
	std::atomic<u32>	mOverruns;
	std::atomic<u32>	mUnderruns;
#endif
};

}	// c62emu

#endif	// __C62EMU_SB_INPUT_H__

