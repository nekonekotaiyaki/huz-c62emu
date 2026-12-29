//--------------------------------------------------------------------------------------------------
// File		: sb_direct_input.cpp
// Desc		: SOUNDBOX 441.1kHz→44.1kHz 直接入力 
//--------------------------------------------------------------------------------------------------
#include "sb_direct_input.h"
#include "common/logger.h"
#include <samplerate.h>
#include <math.h>
#include <stdio.h>

namespace c62emu {

namespace {


	// 出力を始める目標残量と、遅れの上限（フレーム）。
	// 上限を超えたら古い分を捨てる 
	const u32 TARGET_FILL = 2048;
	const u32 MAX_LAG = 4096;
}

//--------------------------------------------------------------------------------------------------
// SbDirectInput
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbDirectInput::SbDirectInput()
{
}
//--------------------------------------------------------------------------------------------------
// ~SbDirectInput
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SbDirectInput::~SbDirectInput()
{
}
//--------------------------------------------------------------------------------------------------
// pull
// Desc		: バッファから読み出す 
// Param	: 読み出し元ストリーム 
//			: フレーム数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SbDirectInput::pull(s16 *stream, s32 numFrames)
{
	u32 w = mWritePos.load(std::memory_order_acquire);
	u32 r = mReadPos.load(std::memory_order_relaxed);
	u32 avail = w - r;

	// 目標残量まで溜まったら出力を始める。
	// それまでは無音 
	if (!Prime(avail, TARGET_FILL)) {
		Silence(stream, numFrames);
		return;
	}

	// 遅れが膨らみすぎたら古い分を捨てる 
	if (avail > MAX_LAG) {
		r = w - TARGET_FILL;
		avail = TARGET_FILL;
	}

	// 足りなくなったら無音を出して溜め直す 
	if (avail < (u32)numFrames) {
		Underrun();
		Silence(stream, numFrames);
		return;
	}

	for (s32 i = 0; i < numFrames; i++) {
		u32 p = ((r + (u32)i) & SB_RING_MASK) * 2;
		stream[i * 2 + 0] = mRing[p + 0];
		stream[i * 2 + 1] = mRing[p + 1];
	}
	mReadPos.store(r + (u32)numFrames, std::memory_order_release);
}

}	// c62emu

