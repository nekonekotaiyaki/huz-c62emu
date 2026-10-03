//--------------------------------------------------------------------------------------------------
// File		: c6230_psg_chan.cpp
// Desc		: SOUNDBOX PSGチャンネル  
//--------------------------------------------------------------------------------------------------
#include "c6230_psg_chan.h"
#include <stdio.h>

namespace c62emu {
namespace c6230 {

namespace {

	// 波形RAM（0-31、5bit符号なし）を出力 
	inline s16 ToSample(u8 wave) {
		return ((s16)((s32)(wave & 0x1f) - 16));
	}
}

//--------------------------------------------------------------------------------------------------
// PsgChannel
// Desc		: コンストラクタ 
// Param	: レジスタ 
//			: ノイズ発生器持ちかどうか（ch5,6） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PsgChannel::PsgChannel(Register *r, bool hasNoise)
{
	// 破棄しちゃダメ 
	mReg = r;

	mNoise = hasNoise ? new PsgNoise() : nullptr;

	// 内部レジスタはリセットされない（不定）が、
	// 安全のために初期化する 
	mFreqL = 0;
	mFreqH = 0;
	mAmpLv = 0;
	mChOn = false;
	mDda = false;
	mPan = 0;
	for (s32 i = 0; i < 32; i++) {
		mWave[i] = 0;
	}
	mDdaValue = 0;
	mWaveAddr = 0;
	mPhaseAccum = 0;
	mOutput = 0;
}
//--------------------------------------------------------------------------------------------------
// ~PsgChannel
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
PsgChannel::~PsgChannel()
{
	if (mNoise) {
		delete mNoise;
	}
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 7.16MHzクロックぶん波形を進める 
//			: 周波数 = 3.58MHz / (32 * n)
//			: chON=1, DDA=0（ミキシングモード）の時だけ進む 
// Param	: 経過クロック数 
//			: LFO用の変調（デフォルト:0=変調なし）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PsgChannel::process(u32 cycles, u32 freqMod)
{
	// キーオフ 
	if (!mChOn) {
		return;
	}

	// 優先順位：ON > NE > DDA（PCエンジン踏襲）
	if (mNoise && mNoise->enabled()) {
		mNoise->process(cycles);
		mOutput = mNoise->output();
		return;
	}

	// DDA
	if (mDda) {
		return;
	}

	// LFOによる変調（ch1以外は0）。0-4095にクランプ 。
	s32 nSigned = (s32)freq() + freqMod;
	if (nSigned < 0) {
		nSigned = 0;
	}
	if (nSigned > 0xfff) {
		nSigned = 0xfff;
	}
	u32 n = (u32)nSigned;

	// n=0は周期が求まらない（無限周波数）のため、位相を進めず出力ホールド 
	// 実機は設定不可としているもの 
	if (n == 0) {
		mPhaseAccum = 0;
		return;
	}

	// 7.16MHz換算では、1サンプルあたり2nクロック毎に1サンプル進む  
	u32 period = 2 * n;
	mPhaseAccum += cycles;
	while (mPhaseAccum >= period) {
		mPhaseAccum -= period;
		mWaveAddr = (mWaveAddr + 1) & 0x1f;
	}

	// 音量（mAmpLv）、パン（mPan）の適用はミキシング側 
	mOutput = ToSample(mWave[mWaveAddr]);
}
//--------------------------------------------------------------------------------------------------
// writeAmpLv
// Desc		: R4書き込み。 DDAビットが1なら毎回波形アドレスをリセットする 
// Param	: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PsgChannel::writeAmpLv(u8 value)
{
	mAmpLv = value & C6230_PSG_R4_AL_MASK;
	mDda = (value & C6230_PSG_R4_DDA) != 0;
	mChOn = (value & C6230_PSG_R4_CHON) != 0;

	// ダイレクトD/Aモードのときは波形アドレスをリセット 
	if (mDda) {
		mWaveAddr = 0;
	}

	// ダイレクトD/Aモードに入ったら、保持している値を出力する 
	// ただしNEが有効なチャンネルでは、NEがDDAより優先される 
	bool noiseOn = mNoise && mNoise->enabled();
	if (mChOn && mDda && !noiseOn) {
		mOutput = ToSample(mDdaValue);
	}
}
//--------------------------------------------------------------------------------------------------
// writeWave
// Desc		: R6書き込み 
//			: DDA=1: D/A変換器へ直接転送。波形RAMは壊さない 
//			: DDA=0,chON=0: 現在のアドレスに格納し、アドレスをインクリメント 
//			: DDA=0,chON=1: 再生中。現在のアドレスに格納するけど進めない。（仕様不明）  
// Param	: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PsgChannel::writeWave(u8 value)
{
	value &= 0x1f;

	// ダイレクトD/Aモードが有効なときは波形を直接ぶっぱ 
	if (mDda) {
		mDdaValue = value;

		// 出力への反映はNEが無効なときだけ。
		bool noiseOn = mNoise && mNoise->enabled();
		if (mChOn && !noiseOn) {
			mOutput = ToSample(value);
		}
		return;
	}

	// 波形書き込み 
	// キーオフのときは波形アドレスをインクリメント 
	mWave[mWaveAddr] = value;
	if (!mChOn) {
		mWaveAddr = (mWaveAddr + 1) & 0x1f;
	}
}
//--------------------------------------------------------------------------------------------------
// writeNoise
// Desc		: R7書き込み。ノイズ発生器を持たないチャンネルは無視される 
// Param	: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void PsgChannel::writeNoise(u8 value)
{
	if (mNoise) {
		mNoise->writeFreq(value);
	}
}


}	// c6230
}	// c62emu

