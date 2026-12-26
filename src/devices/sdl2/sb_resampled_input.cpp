//--------------------------------------------------------------------------------------------------
// File		: sb_resampled_input.cpp
// Desc		: SOUNDBOX ADPCM用 31.47kHz→44.1kHz リサンプル入力 
//--------------------------------------------------------------------------------------------------
#include "sb_resampled_input.h"
#include "common/logger.h"
#include <samplerate.h>
#include <math.h>
#include <stdio.h>

namespace c62emu {

namespace {

	// 出力（プラットフォーム）のサンプリングレート 
	const double OUT_RATE = 44100.0;

	// 入力の公称レート。水平周波数（15.734kHz）の2倍。 
	// エミュレータの実時間の進み方（60fps固定待ちで262/263ライン）とは0.1～0.4%ほどずれるが、
	// 下の残量による補正で吸収する 
	const double IN_RATE_NORMAL = 15734.27 * 2.0;
	const double RATIO_NORMAL = OUT_RATE / IN_RATE_NORMAL;

	// リング残量の目標（入力フレーム）。約65ms。
	// エミュレータは1ラインずつ小刻みに書くが、フレーム単位で待つので、
	// 書き込みは約16msごとの塊になる。
	// 1回のread（1024フレーム=23ms）ぶんを常に賄えるだけの余裕をもたせる。
	// 小さくするとレイテンシは減るが途切れやすくなる 
	const u32 TARGET_FILL = 1024;

	// 残量による比率補正の最大幅（±0.5%）と、追従の強さ
	const double MAX_ADJUST = 0.005;
	const double SMOOTH = 0.1;
}

//--------------------------------------------------------------------------------------------------
// SbResampledInput
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbResampledInput::SbResampledInput()
{
	int err = 0;
	mSrc = src_new(SRC_SINC_FASTEST, 2, &err);
	if (mSrc == NULL) {

		// 変換器が作れないときは、read()は無音になる 
		C62EMU_LOG_WARN("mixer", "SbMixer: failed to src_new.");
	}

	mRatio = RATIO_NORMAL;
	mLastL = 0;
	mLastR = 0;
}
//--------------------------------------------------------------------------------------------------
// ~SbResampledInput
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbResampledInput::~SbResampledInput()
{
	if (mSrc) {
		src_delete(mSrc);
	}
}
//--------------------------------------------------------------------------------------------------
// pull
// Desc		: バッファから読み出す 
// Param	: 読み出し元ストリーム 
//			: フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbResampledInput::pull(s16 *stream, s32 numFrames)
{
	u32 w = mWritePos.load(std::memory_order_acquire);
	u32 r = mReadPos.load(std::memory_order_relaxed);
	u32 avail = w - r;

	// 目標残量まで溜まったら出力を始める。
	// 一度始めたら、途切れる（FillMissingFrames）まで続ける 
	if (!IsBufferReady(avail)) {
		Silence(stream, numFrames);
		return;
	}

	// 変換比を残量に追従させる 
	UpdateRatio(avail);

	// リングから取り出してリサンプル。消費位置は変換後に確定する 
	u32 need = CalcNeedFrames(numFrames, avail);
	LoadInput(r, need);

	u32 used = 0;
	s32 gen = Resample(need, numFrames, &used);
	mReadPos.store(r + used, std::memory_order_release);

	// s16へ。足りなければ埋める 
	ConvertOutput(stream, gen);
	if (gen < numFrames) {
		FillMissingFrames(stream, gen, numFrames);
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// IsBufferReady
// Desc		: 目標残量まで溜まっているか 
// Param	: リングの残量 
// Return	: 真=溜まっている 
//			: 偽=まだ 
//--------------------------------------------------------------------------------------------------
bool SbResampledInput::IsBufferReady(u32 avail)
{
	return ((mSrc != NULL) && Prime(avail, TARGET_FILL));
}
//--------------------------------------------------------------------------------------------------
// UpdateRatio
// Desc		: 比率の更新 
// Param	: リングの残量 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbResampledInput::UpdateRatio(u32 avail)
{
	// 残量が目標より多ければ速めに消費し、少なければ遅くする 
	// 比率=出力/入力。消費を速めるには比率を下げる 
	double err = ((double)avail - (double)TARGET_FILL) / (double)TARGET_FILL;
	if (err > 1.0) {
		err = 1.0;
	}
	if (err < -1.0) {
		err = -1.0;
	}
	double desired = RATIO_NORMAL * (1.0 - MAX_ADJUST * err);
	mRatio += (desired - mRatio) * SMOOTH;
}
//--------------------------------------------------------------------------------------------------
// CalcNeedFrames
// Desc		: 出力に必要な入力フレーム数を求める 
// Param	: 主力フレーム数 
//			: リングの残量 
// Return	: 入力フレーム数 
//--------------------------------------------------------------------------------------------------
u32 SbResampledInput::CalcNeedFrames(s32 numFrames, u32 avail)
{
	u32 need = (u32)ceil((double)numFrames / mRatio) + 8;
	if (need > avail) {
		need = avail;
	}
	if (need > SB_MAX_PULL) {
		need = SB_MAX_PULL;
	}
	return (need);
}
//--------------------------------------------------------------------------------------------------
// LoadInput
// Desc		: リングからmInへ読み出し。読み出し位置は進めない
// Param	: 読み出し位置 
//			: フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbResampledInput::LoadInput(u32 readPos, u32 frames)
{
	const float inv = 1.0f / 32768.0f;
	for (u32 i = 0; i < frames; i++) {
		u32 p = ((readPos + i) & SB_RING_MASK) * 2;
		mIn[i * 2 + 0] = (float)mRing[p + 0] * inv;
		mIn[i * 2 + 1] = (float)mRing[p + 1] * inv;
	}
}
//--------------------------------------------------------------------------------------------------
// Resample
// Desc		: リサンプルする 
// Param	: 入力フレーム数 
//			: 出力フレーム数（要求） 
//			: 消費した入力フレーム数を受け取るポインタ 
// Return	: 生成した出力フレーム数 
//--------------------------------------------------------------------------------------------------
s32 SbResampledInput::Resample(u32 inFrames, s32 outFrames, u32 *used)
{
	*used = 0;
	if (inFrames == 0) {
		return (0);
	}

	SRC_DATA d = {};
	d.data_in = mIn;
	d.data_out = mOut;
	d.input_frames = (long)inFrames;
	d.output_frames = (long)outFrames;
	d.input_frames_used = 0;
	d.output_frames_gen = 0;
	d.end_of_input = 0;
	d.src_ratio = mRatio;

	// リサンプル 
	int err = src_process(mSrc, &d);
	if (err != 0) {
		C62EMU_LOG_WARN("mixer", "SbMixer: failed to src_process.:%s", src_strerror(err));
		return (0);
	}
	*used = (u32)d.input_frames_used;
	return ((s32)d.output_frames_gen);
}
//--------------------------------------------------------------------------------------------------
// ConvertOutput
// Desc		: mOut をs16にして書き出す。最後の値も覚えておく 
// Param	: 書き出し先 
//			: フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbResampledInput::ConvertOutput(s16 *stream, s32 frames)
{
	for (s32 i = 0; i < frames * 2; i++) {
		float v = mOut[i] * 32767.0f;
		if (v > 32767.0f) {
			v = 32767.0f;
		}
		if (v < -32767.0f) {
			v = -32767.0f;
		}
		stream[i] = v;
	}
	if (frames > 0) {
		mLastL = stream[frames * 2 - 2];
		mLastR = stream[frames * 2 - 1];
	}
}
//--------------------------------------------------------------------------------------------------
// FillMissingFrames
// Desc		: 足りなかった分を最後の値で埋め、次は溜め直す 
// Param	: 書き出し先 
//			: 生成できたフレーム数 
//			: 要求されたフレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbResampledInput::FillMissingFrames(s16 *stream, s32 gen, s32 numFrames)
{
	for (s32 i = gen; i < numFrames; i++) {
		stream[i * 2 + 0] = mLastL;
		stream[i * 2 + 1] = mLastR;
	}
	Underrun();
}

}	// c62emu

