//--------------------------------------------------------------------------------------------------
// File		: sb_resampled_input.h
// Desc		: SOUNDBOX リサンプル入力（→44.1kHz） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SB_RESAMPLED_INPUT_H__
#define	__C62EMU_SB_RESAMPLED_INPUT_H__

#include "common/types.h"
#include "sb_input.h"

// libsamplerate（samplerate.hはcpp側でインクルードする）
struct SRC_STATE_tag;

namespace c62emu {

class SbResampledInput : public SbInput {
public:
	SbResampledInput(double inRate);
	virtual ~SbResampledInput();

	// 出力側へ44.1kHzで取り出す 
	virtual void pull(s16 *stream, s32 numFrames) override;	

private:
	bool IsBufferReady(u32 avail);
	void UpdateRatio(u32 avail);
	u32 CalcNeedFrames(s32 numFrames, u32 avail);
	void LoadInput(u32 readPos, u32 frames);
	s32 Resample(u32 inFrames, s32 outFrames, u32 *used);
	void ConvertOutput(s16 *stream, s32 frames);
	void FillMissingFrames(s16 *stream, s32 gen, s32 numFrames);
	

	// リサンプラ 
	SRC_STATE_tag	*mSrc;
	double	mRatioNormal;	// 公称の出力/入力比 
	double	mRatio;			// 現在の出力/入力比 
	u32		mTargetFill;	// リング残量の目標（入力フレーム） 
	s16		mLastL;
	s16		mLastR;
	float	mIn[SB_MAX_PULL * 2];
	float	mOut[SB_MAX_PULL * 2];

};

}	// c62emu

#endif	// __C62EMU_SB_RESAMPLED_INPUT_H__
		
