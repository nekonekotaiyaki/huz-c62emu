//--------------------------------------------------------------------------------------------------
// File		: sb_mixer.cpp
// Desc		: SOUNDBOX オーディオミキサー 
//--------------------------------------------------------------------------------------------------
#include "sb_mixer.h"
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
	const u32 TARGET_FILL = 2048;
	//const u32 TARGET_FILL = 8192;

	// 残量による比率補正の最大幅（±0.5%）と、追従の強さ
	const double MAX_ADJUST = 0.005;
	const double SMOOTH = 0.1;
}

//--------------------------------------------------------------------------------------------------
// SbMixer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbMixer::SbMixer()
{
	int err = 0;
	mSrc = src_new(SRC_SINC_FASTEST, 2, &err);
	if (mSrc == NULL) {

		// 変換器が作れないときは、read()は無音になる 
		C62EMU_LOG_WARN("mixer", "SbMixer: failed to src_new.");
	}

	for (s32 i = 0; i < RING_FRAMES * 2; i++) {
		mRing[i] = 0;
	}
	mWritePos.store(0);
	mReadPos.store(0);
	mRatio = RATIO_NORMAL;
	mPrimed = false;
	mLastL = 0;
	mLastR = 0;

#ifdef C62EMU_DEBUG
	mOverruns.store(0);
	mUnderruns.store(0);
#endif
}
//--------------------------------------------------------------------------------------------------
// ~SbMixer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbMixer::~SbMixer()
{
	if (mSrc) {
		src_delete(mSrc);
	}
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: バッファに書き込む 
// Param	: 書き込み元ストリーム 
//			: サンプル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::write(const s16 *stream, s32 numSamples)
{
	u32 w = mWritePos.load(std::memory_order_relaxed);
	u32 r = mReadPos.load(std::memory_order_acquire);

	u32 freeFrames = RING_FRAMES - (w - r);
	u32 n = (u32)numSamples;

	// 入り切らないぶんは捨てる（読み手のインデックスは触らない）
	if (n > freeFrames) {

#ifdef C62EMU_DEBUG
		mOverruns.fetch_add(1, std::memory_order_relaxed);
#endif
		n = freeFrames;
	}
#ifdef C62EMU_DEBUG
	static FILE *log = fopen("write_n.log", "w");
	if (log) fprintf(log, "%d %u %u %u\n", numSamples, freeFrames, n, w - r);
#endif	

	for (u32 i = 0; i < n; i++) {
		u32 p = ((w + i) & RING_MASK) * 2;
		mRing[p + 0] = stream[i * 2 + 0];
		mRing[p + 1] = stream[i * 2 + 1];
	}
	mWritePos.store(w + n, std::memory_order_release);
}
//--------------------------------------------------------------------------------------------------
// read
// Desc		: バッファから読み出す 
// Param	: 読み出し元ストリーム 
//			: サンプル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::read(s16 *stream, s32 numSamples)
{
	s32 done = 0;
	while (done < numSamples) {
		s32 n = numSamples - done;
		if (n > MAX_OUT) {
			n = MAX_OUT;
		}
		SendToAudioOut(stream + done * 2, n);
		done += n;
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// SendToAudioOut
// Desc		: プラットフォームの出力バッファへ、フレームを送る 
//			: read() が、1回にMAX_OUTフレームまで刻んで呼ぶ。 
// Param	: 読み出し先 
//			: フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::SendToAudioOut(s16 *stream, s32 numFrames)
{
	u32 w = mWritePos.load(std::memory_order_acquire);
	u32 r = mReadPos.load(std::memory_order_relaxed);
	u32 avail = w - r;

	// 目標残量まで溜まったら出力を始める。
	// 一度始めたら、途切れる（FillMissingFrames）まで続ける 
	if (!mPrimed && IsBufferReady(avail)) {
		mPrimed = true;
	}

	// 開始直後や、途切れた後の貯め直し中は無音で埋める 
	if (!mPrimed) {
		for (s32 i = 0; i < numFrames * 2; i++) {
			stream[i] = 0;
		}
		return;
	}

	// 変換比を残量に追従させる 
	UpdateRatio(avail);
#ifdef C62EMU_DEBUG
static FILE *log = fopen("ratio.log", "w");
if (log) fprintf(log, "%.6f %u\n", mRatio, avail);
#endif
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
// IsBufferReady
// Desc		: 目標残量まで溜まっているか 
// Param	: リングの残量 
// Return	: 真=溜まっている 
//			: 偽=まだ 
//--------------------------------------------------------------------------------------------------
bool SbMixer::IsBufferReady(u32 avail)
{
	return ((mSrc != NULL) && (avail >= TARGET_FILL));
}
//--------------------------------------------------------------------------------------------------
// UpdateRatio
// Desc		: 比率の更新 
// Param	: リングの残量 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbMixer::UpdateRatio(u32 avail)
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
u32 SbMixer::CalcNeedFrames(s32 numFrames, u32 avail)
{
	u32 need = (u32)ceil((double)numFrames / mRatio) + 8;
	if (need > avail) {
		need = avail;
	}
	if (need > MAX_OUT) {
		need = MAX_OUT;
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
void SbMixer::LoadInput(u32 readPos, u32 frames)
{
	const float inv = 1.0f / 32768.0f;
	for (u32 i = 0; i < frames; i++) {
		u32 p = ((readPos + i) & RING_MASK) * 2;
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
s32 SbMixer::Resample(u32 inFrames, s32 outFrames, u32 *used)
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
void SbMixer::ConvertOutput(s16 *stream, s32 frames)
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
void SbMixer::FillMissingFrames(s16 *stream, s32 gen, s32 numFrames)
{
#ifdef C62EMU_DEBUG
	mUnderruns.fetch_add(1, std::memory_order_relaxed);
#endif

	for (s32 i = 0; i < numFrames; i++) {
		stream[i * 2 + 0] = mLastL;
		stream[i * 2 + 1] = mLastR;
	}
	mPrimed = false;
}


// アクセス関数 
SbMixer *CreateSbMixer()
{
	SbMixer *mixer = new SbMixer();
	return (mixer);
}

}	// c62emu

