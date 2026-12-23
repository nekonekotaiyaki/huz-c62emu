//--------------------------------------------------------------------------------------------------
// File		: c6230_psg.cpp
// Desc		: SOUNDBOX PSG コア 
//--------------------------------------------------------------------------------------------------
#include "c6230_psg.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace c62emu {
namespace c6230 {

namespace {

	// PSGのクロックと、出力（プラットフォーム）のサンプリングレート 
	const u64 PSG_CLOCK = 7159090;
	const u64 OUT_RATE = 44100;
 
	// 1チャンネルの波形(±16)に掛ける係数。仕様の比率(ADPCM#1:#2:LINE:PSG=1:1:1:2)は崩さず、 
	// こちらで音量を調整する。1024は実測ベース（2048だと1ch単体でクリップしていた） 
	const s32 CH_SCALE = 1024;
}

//--------------------------------------------------------------------------------------------------
// Psg
// Desc		: コンストラクタ 
// Param	: レジスタ  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Psg::Psg(Register *r)
{
	// 破棄しちゃダメ 
	mReg = r;

	for (s32 i = 0; i < MAX_SLOTS; i++) {
		bool hasNoise = (i == 4) || (i == 5);	// ch5,ch6
		mChannels[i] = new PsgChannel(r, hasNoise);
	}
	mLfo = new PsgLfo(r);

	mSampleAcc = 0;
	mStepAcc = 0;
	mFrameCount = 0;
	memset(mFrames, 0, sizeof(mFrames));

	// 減衰テーブル。1ステップ=1.5dB
	for (s32 i = 0; i < 96; i++) {
		double gain = pow(10.0, -(i * 1.5) / 20.0);
		mGainTable[i] = (s32)(16384.0 * gain + 0.5);
	}
}
//--------------------------------------------------------------------------------------------------
// ~Psg
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Psg::~Psg()
{
	for (s32 i = 0; i < MAX_SLOTS; i++) {
		delete mChannels[i];
	}
	delete mLfo;
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: レジスタ書き込み。チャンネル固有はメンバ変数 
// Param	: レジスタ番号 
//			: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Psg::writeReg(u8 no, u8 value)
{
	// 全チェンネル共通 
	switch (no) {
	case C6230_REG_PSG_CHSEL:
	case C6230_REG_PSG_MAL:
	case C6230_REG_PSG_LFOFRQ:
	case C6230_REG_PSG_LFOCR:
		if (no == C6230_REG_PSG_CHSEL) {
			value &= 0x7;
		}
		else if (no == C6230_REG_PSG_LFOCR) {
			u8 cr = mReg->getReg(C6230_REG_PSG_LFOCR);
			u8 lfctl = value & C6230_PSG_R9_CTL_MASK;
			u8 lftrg = value & C6230_PSG_R9_TRG;

			// LF TRGが新たに立った瞬間、アドレスを0に戻して停止 
			if (lftrg && !(cr & C6230_PSG_R9_TRG)) {
				mLfo->clearStatus();
			}
		}
		mReg->setReg(no, value);
		return;
	}

	// チャンネルセレクト 
	u32 slot = mReg->getReg(C6230_REG_PSG_CHSEL);
	PsgChannel *chan = mChannels[slot];

	// チャンネル固有 
	switch (no) {
	case C6230_REG_PSG_FRQL:	chan->setFreqL(value); break;
	case C6230_REG_PSG_FRQH:	chan->setFreqH(value); break;
	case C6230_REG_PSG_AL:		chan->writeAmpLv(value); break;
	case C6230_REG_PSG_PAN:		chan->setPan(value); break;
	case C6230_REG_PSG_WAVE:	chan->writeWave(value); break;
	case C6230_REG_PSG_NOISE:

		// ノイス発生器があるのはch5,6のみ 
		if ((slot == 4) || (slot == 5)) {
			chan->writeNoise(value);
		}
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// onClock
// Desc		: 7.16MHzクロックを受け取り、44.1kHzでフレームを生成する 
// Param	: 経過クロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Psg::onClock(u32 cycles)
{
	mSampleAcc += (u64)cycles * OUT_RATE;
	while (mSampleAcc >= PSG_CLOCK) {
		mSampleAcc -= PSG_CLOCK;

		// 1フレーム分のクロック数（162か163になり、平均162.3） 
		mStepAcc += PSG_CLOCK;
		u32 step = (u32)(mStepAcc / OUT_RATE);
		mStepAcc -= (u64)step * OUT_RATE;

		// LFO: ch1,ch2ともにONのときのみ有効 
		bool lfoActive = mLfo->enabled() && mChannels[0]->isOn() && mChannels[1]->isOn();
		if (lfoActive) {
			mLfo->process(step, mChannels[1]->freq());
		}

		// ch2を動かす 
		mChannels[1]->process(step);

		// ch1はLFOが有効ならch2の波形データで周波数を変調する 
		if (lfoActive) {
			u8 wave = mChannels[1]->waveAt(mLfo->waveAddr());
			s32 freqMod = mLfo->modulateDelta(wave);
			mChannels[0]->process(step, freqMod);
		}
		else {
			mChannels[0]->process(step);
		}

		// ch3-ch6
		for (s32 i = 2; i < NUM_CHANNELS; i++) {
			mChannels[i]->process(step);
		}
		MixFrame();
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// MixFrame
// Desc		: 6チャンネルをミキシングして1フレーム（L,R）をバッファに積む 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Psg::MixFrame()
{
	if (mFrameCount >= MAX_FRAMES) {
		return;
	}

	u8 mal = mReg->getReg(C6230_REG_PSG_MAL);
	u8 mall = (mal >> 4) & 0xf;
	u8 malr = (mal >> 0) & 0xf;

	s32 accL = 0;
	s32 accR = 0;
	for (s32 i = 0; i < NUM_CHANNELS; i++) {
		PsgChannel *chan = mChannels[i];
		if (!chan->isOn()) {
			continue;
		}
		s32 s = chan->output();
		u8 pan = chan->pan();
		u8 panl = (pan >> 4) & 0xf;
		u8 panr = (pan >> 0) & 0xf;
		u8 al = chan->ampLv();
		s32 gl = ApplyGain(s, mall, panl, al);
		s32 gr = ApplyGain(s, malr, panr, al);
		if (i == 4) {
			//printf("MixFrame ch5: s=%d panl=%d panr=%d al=%d gL=%d gR=%d\n", s, panl, panr, al, gl, gr);
		}
		accL += gl;
		accR += gr;
	}
	mFrames[mFrameCount * 2 + 0] = accL;
	mFrames[mFrameCount * 2 + 1] = accR;
	mFrameCount++;
}
//--------------------------------------------------------------------------------------------------
// ApplyGain
// Desc		: 片側の音量を適用する。
//			: R1,R5は1ステップ3dB、R4は1.5dB
// Param	: サンプル 
//			: メインアンプレベル（片側 4bit） 
//			: チャンネル音量（片側 4bit） 
//			: チャンネルアンプレベル 
// Return	: 適用後のサンプル 
//--------------------------------------------------------------------------------------------------
s32 Psg::ApplyGain(s32 sample, u8 mal, u8 pan, u8 al)
{
	// ボリュームが０ 
	if ((mal == 0) || (pan == 0) || (al == 0)) {
		return (0);
	}

	// 3dB単位の減衰量の我が15以上なら無音 
	s32 diff = (15 - mal) + (15 - pan) + (15 - (al >> 1));
	if (diff >= 15) {
		return (0);
	}

	// 1.5dB単位に換算（R1,R5は2ステップぶん、ALは1ステップぶん） 
	s32 units = (15 - mal) * 2 + (15 - pan) * 2 + (31 - al);
	return ((sample * CH_SCALE * mGainTable[units]) >> 14);
}


}	// c6230
}	// c62emu

