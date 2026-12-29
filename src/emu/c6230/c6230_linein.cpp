//--------------------------------------------------------------------------------------------------
// File		: c6230_linein.cpp
// Desc		: SOUNDBOX ラインイン 
//--------------------------------------------------------------------------------------------------
#include "c6230_linein.h"
#include <string.h>

// 1フレーム（44.1kHz）の長さ（1/100us） 
#define	FRAME_TIME			(2268)

// PCM入力ボリューム。信号のピークを1023に分けたステップで表す 
#define	PCM_LEVEL_MAX		(1023)
#define	PCM_LEVEL_MIN		(16)		// これより下は、0まで1度に変わる 
#define	PCM_MUTE_TIME		(295616)	// そのときにかかる時間（1/100us） 

namespace c62emu {
namespace c6230 {

//--------------------------------------------------------------------------------------------------
// LineIn
// Desc		: コンストラクタ 
// Param	: レジスタ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
LineIn::LineIn(Register *r)
{
	// 破棄しない 
	mReg = r;
	memset(mVolume, 0, sizeof(mVolume));

	mFrameCount = 0;
	memset(mFrames, 0, sizeof(mFrames));
}
//--------------------------------------------------------------------------------------------------
// ~LineIn
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
LineIn::~LineIn()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void LineIn::reset()
{
	// ボリュームは最大減衰（無音）から始まる 
	mFrameCount = 0;
	memset(mVolume, 0, sizeof(mVolume));
}
//--------------------------------------------------------------------------------------------------
// writeCdAudio
// Desc		: CD-DA のフレームに、PCM入力ボリュームをかけて溜める。Core::process でミキサーへ渡される 
// Param	: s16 ステレオ 
//			: フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void LineIn::writeCdAudio(const s16 *stereo, u32 frames)
{
	u32 room = C6230_LINEIN_MAX_FRAMES - mFrameCount;
	if (frames > room) {
		frames = room;
	}
	LatchVolume();
	for (u32 i = 0; i < frames; i++) {
		s32 *dest = &mFrames[(mFrameCount + i) * 2];
		for (s32 ch = 0; ch < 2; ch++) {
			SlideVolume(ch);
			dest[ch] = (stereo[i * 2 + ch] * mVolume[ch].level) / PCM_LEVEL_MAX;
		}
	}
	mFrameCount += frames;
}
//--------------------------------------------------------------------------------------------------
// settleVolume
// Desc		: 音が来ていないときに、ボリュームの変化を終わらせる。変化は最大でも約7.5msなので、
//			: 1フレーム（画面）ごとに呼べば足りる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void LineIn::settleVolume()
{
	LatchVolume();
	for (s32 ch = 0; ch < 2; ch++) {
		mVolume[ch].level = mVolume[ch].target;
		mVolume[ch].time = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// LatchVolume
// Desc		: R15、R16 が書き換わっていたら、向かう先の音量を決める。
//			: マニュアルの表のとおり、上げるときと下げるときで、行き先が少し違う 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void LineIn::LatchVolume()
{
	for (s32 ch = 0; ch < 2; ch++) {
		VOLUME *v = &mVolume[ch];
		u8 reg = mReg->getReg((u8)(C6230_REG_PCM_VOLL + ch)) & C6230_PCM_VOL_MASK;
		if (reg == v->reg) {
			continue;
		}
		bool up = (reg > v->reg);
		if (reg == 0) {
			v->target = 0;
		}
		else if (up || (reg == C6230_PCM_VOL_MASK)) {
			v->target = (reg * 16) + 15;
		}
		else {
			v->target = reg * 16;
		}
		v->reg = reg;
		v->time = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// SlideVolume
// Desc		: ボリュームを、1フレームぶん行き先へ近づける。
//			: 1ステップにかかる時間は、音量が半分になるごとに2倍になる（マニュアルの表） 
// Param	: チャンネル（0=L、1=R） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void LineIn::SlideVolume(s32 ch)
{
	VOLUME *v = &mVolume[ch];
	if (v->level == v->target) {
		return;
	}
	v->time += FRAME_TIME;
	while (v->level != v->target) {

		// 0 と 16 の間は、1度に変わる 
		if ((v->level < PCM_LEVEL_MIN) || ((v->level == PCM_LEVEL_MIN) && (v->target == 0))) {
			if (v->time < PCM_MUTE_TIME) {
				break;
			}
			v->time -= PCM_MUTE_TIME;
			v->level = (v->target == 0) ? 0 : PCM_LEVEL_MIN;
			continue;
		}

		s32 cost = 149;
		for (s32 band = 512; v->level < band; band >>= 1) {
			cost <<= 1;
		}
		if (v->time < cost) {
			break;
		}
		v->time -= cost;
		v->level += (v->target > v->level) ? 1 : -1;
	}
}

}	// c6230
}	// c62emu

