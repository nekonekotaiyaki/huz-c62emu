//--------------------------------------------------------------------------------------------------
// File		: c6230_adp.cpp
// Desc		: SOUNDBOX ADPCM
//--------------------------------------------------------------------------------------------------
#include "c6230_adp.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

namespace c62emu {
namespace c6230 {

//--------------------------------------------------------------------------------------------------
// Adpcm
// Desc		: コンストラクタ 
// Param	: レジスタ  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Adpcm::Adpcm(Register *r)
{
	// 破棄しちゃだめ 
	mReg = r;

	mChannel[0] = new AdpChannel();
	mChannel[1] = new AdpChannel();

	// ボリュームテーブル 
	// D5-D0=3FHで最大。1減る毎に約1.5dB減衰。-52.5dB(1CH)まで、1BH以下は-∞
	for (s32 i = 0; i < 64; i++) {
		if (i < 0x1c) {
			mVolumeTable[i] = 0;
		}
		else {
			double gain = pow(10.0, -(0x3f - i) * 1.5 / 20.0);
			mVolumeTable[i] = (s32)(16384.90 * gain + 0.5);
		}
	}
	mFrameCount = 0;
	memset(mFrames, 0, sizeof(mFrames));
}
//--------------------------------------------------------------------------------------------------
// ~Adpcm
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Adpcm::~Adpcm()
{
	delete mChannel[0];
	delete mChannel[1];
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Adpcm::reset()
{
	for (s32 i = 0; i < 2; i++) {
		mChannel[i]->reset();

		// 実際のレジスタに合わせて0クリア 
		mChannel[i]->setDiv(0);
		mChannel[i]->setInterp(false);
		mChannel[i]->setReset(false);
		mChannel[i]->setVolumeL(0);
		mChannel[i]->setVolumeR(0);
	}
	mFrameCount = 0;
}
//--------------------------------------------------------------------------------------------------
// onTick
// Desc		: HSYNCでK-BUSに書き込まれたときに呼ばれれる 
// Param	: K-BUS
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Adpcm::onTick(IKbus *kbus)
{
	// ボリューム（R11-R14）はこのHSYNCで適用される 
	for (u8 chan = 0; chan < 2; chan++) {
		u8 l = mReg->getReg(C6230_REG_ADP_VOLL0 + (chan * 2)) & C6230_ADP_VOL_MASK;
		u8 r = mReg->getReg(C6230_REG_ADP_VOLR0 + (chan * 2)) & C6230_ADP_VOL_MASK;
		mChannel[chan]->setVolumeL(l);
		mChannel[chan]->setVolumeR(r);
	}

	// ADPCMのフェッチ。（31.47kHzで2スロット） 
	u32 sig = kbus->signal();
	u32 data = kbus->fetch();
	s32 accL[2] = {0, 0};
	s32 accR[2] = {0, 0};

	for (s32 chan = 0; chan < 2; chan++) {
		s16 pcm[2] = {0, 0};

		// データは下位16bit、上位16bitに各チャンネルデータを載せた。 
		// KICKはACTIVEのときにしか立たないため、KICKだけ見れば良い。 
		// 来ないときは最後の値でホールドする（ホールド機能）
		u32 s = (sig >> (chan * 16)) & 0xffff;
		u16 d = (data >> (chan * 16)) & 0xffff;
		bool kick = (s & KBUS_SIG_KICK) != 0;

		// 32kHzとして処理 
		mChannel[chan]->process(kick, d, pcm);

		// ボリュームを発生させる。ボリュームレベルに対しての実際のdBを取得 
		s32 gl = mVolumeTable[mChannel[chan]->volumeL()];
		s32 gr = mVolumeTable[mChannel[chan]->volumeR()];

		// チャンネルをミキシング 
		for (s32 slot = 0; slot < 2; slot++) {
			accL[slot] += (pcm[slot] * gl) >> 14;
			accR[slot] += (pcm[slot] * gr) >> 14;
		}
	}

	// LRをバッファに溜める 
	if ((mFrameCount + 2) <= 1024) {
		s32 *dest = &mFrames[mFrameCount * 2];
		for (s32 slot = 0; slot < 2; slot++) {
			dest[slot * 2 + 0] = accL[slot];
			dest[slot * 2 + 1] = accR[slot];
		}
		mFrameCount += 2;
	}

	// CRを反映する。次のHSYNCで有効になる 
	u8 cr = mReg->getReg(C6230_REG_ADP_CR);
	u8 div = cr & C6230_ADP_CR_DIV_MASK;
	for (u8 chan = 0; chan < 2; chan++) {
		mChannel[chan]->setDiv(div);
		mChannel[chan]->setInterp((cr & (C6230_ADP_CR_LINEAR0 << chan)) != 0);
		mChannel[chan]->setReset((cr & (C6230_ADP_CR_RESET0 << chan)) != 0);
	}
}

}	// c6230
}	// c62emu

