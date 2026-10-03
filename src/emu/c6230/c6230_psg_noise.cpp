//--------------------------------------------------------------------------------------------------
// File		: c6230_psg_nose.cpp
// Desc		: SOUNDBOX PSG ノイズ発生器（ch5,6のみ搭載） 
//--------------------------------------------------------------------------------------------------
#include "c6230_psg_noise.h"
#include <stdio.h>

// 18bit LFSR（PCエンジン踏襲）。タップ位置 D0,D1,D11,D12,D17
#define	LFSR_MASK	(0x3ffff)

namespace c62emu {
namespace c6230 {

//--------------------------------------------------------------------------------------------------
// PsgNoise
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PsgNoise::PsgNoise()
{
	mIsEnabled = false;
	mFreq = 0;
	mLfsr = 0x3fffe;
	mPhaseAccum = 0;
	mOutput = 0; 

	// LFSRについて
	// 18bit全て1(0x3ffff)は、D0,D1,D11,D12,D17の5タップXORの帰還が常に1になり、 
	// シフトしても最上位に1が補充され続けて変化しない不動点（ロックアップ）になる。 
	// 1bitだけ0にして回避する 
}
//--------------------------------------------------------------------------------------------------
// ~PsgNoise
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PsgNoise::~PsgNoise()
{
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 7.16MHzのクロック分LFSRを進める 
//			: fNCL = fmaster / (2*32*2*NF)。NFはfreq(R7下位5bit）の補数（0/1反転）
//			: 7.16MHz換算では、1サンプルあたり2*32*2*NF = 128*NFクロック 
// Param	: 経過クロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PsgNoise::process(u32 cycles)
{
	// 無効 
	if (!mIsEnabled) {
		return;
	}

	// ノイズ周波数取得 
	// NF=0(freq=0x1f)は不定のため、位相を進めず出力もホールドする 
	// 実機は設定不可としているもの 
	u32 nf = (-mFreq) & C6230_PSG_R7_FRQ_MASK;
	if (nf == 0) {
		mPhaseAccum = 0;
		return;
	}

	// ノイズ発生 
	u32 period = 128 * nf;
	mPhaseAccum += cycles;
	while (mPhaseAccum >= period) {
		mPhaseAccum -= period;

		// 18bit LFSR。
		// D0,D1,D11,D12,D17のXORをbit17へ帰還し、右シフト（PCエンジン踏襲）
		u32 fb = (mLfsr ^ (mLfsr >> 1) ^ (mLfsr >> 11) ^ (mLfsr >> 12) ^ (mLfsr >> 17)) & 0x1;
		mLfsr = ((mLfsr >> 1) | (fb << 17)) & LFSR_MASK;
		//printf("LFSR update: mLfsr=%06x bit0=%d\n", mLfsr, mLfsr & 1);
	}

	// LFSRの最下位ビットで振幅を決める（±16相当。波形DACと桁を合わせる）
	mOutput = (mLfsr & 1) ? 15 : -16;
}
//--------------------------------------------------------------------------------------------------
// writeFreq
// Desc		: R7書き込み 
// Param	: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PsgNoise::writeFreq(u8 value)
{
	mIsEnabled = (value & C6230_PSG_R7_NE) != 0;
	mFreq = value & C6230_PSG_R7_FRQ_MASK;
	printf("writeNoise: value=%x, mIsEnabled=%d, mFreq=%x\n",
		value,
		mIsEnabled,
		mFreq);
}


}	// c6230
}	// c62emu

