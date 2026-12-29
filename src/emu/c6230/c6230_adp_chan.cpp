//--------------------------------------------------------------------------------------------------
// File		: c6230_adp_chan.cpp
// Desc		: SOUNDBOX ADPCMチャンネル 
//--------------------------------------------------------------------------------------------------
#include "c6230_adp_chan.h"
#include <math.h>

// val, min, max
#define	CLAMP(a, b, c)		(((a) < (b)) ? (b) : (((a) > (c)) ? (c) : (a)))
#define CUTOFF(x, a, b)		(((x) > (a) && (x) < (b)) ? 0 : (x))

// fixed pos32
#define	FIXED_SHIFT			(3)
#define	FIXED_HALF			(1 << (FIXED_SHIFT-1))
#define	FIXED_ONE			(1 << FIXED_SHIFT)
#define	FIXED_MUL(a,b)		(((a) * (b)) >> FIXED_SHIFT)
#define	FIXED_DIV(a, b)		(((a) << FIXED_SHIFT) / (b))
#define	FIXED_ROUND(val)	(((val) >= 0) ? (val) + FIXED_HALF : (val) - FIXED_HALF)
#define	FIXED_FROM_F(val)	((s32)roundf((val) * (float)FIXED_ONE))
#define	FIXED_FROM_I(val)	((s32)((val) << FIXED_SHIFT))
#define	FIXED_TO_F(val)		((float)(val) / (float)FIXED_ONE)
#define	FIXED_TO_I(val)		((s32)((val) >> FIXED_SHIFT))

// 無音のときのPCM値（12bit、0-4095）
#define	ADP_PCM_CENTER		(0x800)

namespace c62emu {
namespace c6230 {

//--------------------------------------------------------------------------------------------------
// AdpChannel
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AdpChannel::AdpChannel()
{
	mDiv = 0;
	mInterp = false;
	mInReset = false;
	mVolL = 0;
	mVolR = 0;

	// デコーダの状態は reset() で決まる（コンストラクタでは呼ばない。持ち主が呼ぶ）。それまでは0 
	mPcmVal = 0;
	mScaleVal = 0;
	mScaleLv = 0;
	for (s32 i = 0; i < 4; i++) {
		mOutputs[i] = 0;
		mBase[i] = 0;
		mDelta[i] = 0;
	}
	mLast = 0;
	mPhase = 0;
}
//--------------------------------------------------------------------------------------------------
// ~AdpChannel
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AdpChannel::~AdpChannel()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: デコーダの状態のリセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpChannel::reset()
{
	// リセット解除後の演算は、この値より始まります。
	// PCM値 [P(N)] 800H（12BITとしたときの値。範囲は000H-FFFH）
	// スケール値 [S(N)] 16
	// スケールレベル [S'(N)] 0
	// マニュアルのソフトリセットの説明には200Hとあるが、「PCM値算出上の制限」の初期値は800H。
	// 200Hは、10BITで数えた真ん中（800H>>2）と考えられる 
	mPcmVal = FIXED_FROM_I(ADP_PCM_CENTER);
	mScaleVal = FIXED_FROM_I(16);
	mScaleLv = 0;

	// バッファクリア 
	for (s32 i = 0; i < 4; i++) {
		mOutputs[i] = 0;
		mBase[i] = 0;
		mDelta[i] = 0;
	}
	mLast = 0;
	mPhase = 32;	// 全スロットがホールド状態になる値 
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 1ライン（31.47kHzで2スロット）進める 
// Param	: 新しいデータが届いたかどうか 
//			: データ（16bit=4サンプル） 
//			: 出力先（2スロット）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpChannel::process(bool kick, u16 input, s16 *out)
{
	// リセット状態ならリセット。出力は無音 
	if (mInReset) {
		reset();
		out[0] = 0;
		out[1] = 0;
		return;
	}

	// データがKSから送信されている 
	if (kick) {
		Decode(input);
	}

	// 進める 
	Step(out);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Decode
// Desc		: 4サンプルぶんデコードする 
// Param	: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpChannel::Decode(u16 input)
{
	// 4bit取り出す 
	mOutputs[0] = DecodeInternal((input >>  0) & 0xf);
	mOutputs[1] = DecodeInternal((input >>  4) & 0xf);
	mOutputs[2] = DecodeInternal((input >>  8) & 0xf);
	mOutputs[3] = DecodeInternal((input >> 12) & 0xf);

	// 補間用に各サンプルの移動量を求める 	
	s32 prev = mLast;
	for (s32 i = 0; i < 4; i++) {
		mBase[i] = prev;
		mDelta[i] = (s32)mOutputs[i] - prev;
		prev = mOutputs[i];
	}
	mLast = prev;

	// 新しいワードの先頭から消費を始める 
	mPhase = 0;
}
//--------------------------------------------------------------------------------------------------
// Step
// Desc		: 31.47kHzで2スロットぶんのPCMを出す 
//			: 1サンプルはk=2^div スロット続く。ワードは4Kスロット=2K onTickぶん
// Param	: 出力先（2スロット） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AdpChannel::Step(s16 *out)
{
	s32 K = 1 << mDiv;	// 2^div

	for (s32 slot = 0; slot < 2; slot++) {
		s32 s = mPhase * 2 + slot;	// ワード内のスロット位置 
		s32 idx = s >> mDiv;		// サンプル番号 

		// 4サンプルを使い切った。次のデータが来るまでホールド 
		if (idx > 3) {
			out[slot] = (s16)mLast;
			continue;
		}

		s32 v = mBase[idx];
		if (mInterp && (K > 1)) {

			// 32kHz以外で補間が有効なら補間する 
			// PCM(n-1) + d(n) * (j / K) j=1..K。
			s32 j = (s & (K -1)) + 1;
			v += (mDelta[idx] * j) >> mDiv;
		}
		out[slot] = (s16)v;
	}

	// 溜まるまで 
	if (mPhase < 32) {
		mPhase++;
	}
}
//--------------------------------------------------------------------------------------------------
// DecodeInternal
// Desc		: ADPCMサンプルのデコード 
// Param	: 4bitのサンプル 
// Return	: デコード後のPCM 
//--------------------------------------------------------------------------------------------------
s16 AdpChannel::DecodeInternal(u8 adp_val)
{
	// ADPCM 12bit化後のボリューム範囲 
	static const s32 MinPcmVal = 0;
	static const s32 MaxPcmVal = FIXED_FROM_F(4095.875f);

	// ADPCM スケールテーブル 
	static const s32 ScaleTable[49] = {
		  16,  17,  19,  21,  23,  25,  28,  31,
		  34,  37,  41,  45,  50,  55,  60,  66,
		  73,  80,  88,  97, 107, 118, 130, 143,
		 157, 173, 190, 209, 230, 253, 279, 307,
		 337, 371, 408, 449, 494, 544, 598, 658,
		 724, 796, 876, 963,1060,1166,1282,1411,
		1552,
	};
	// ADPCM 変化量テーブル 
	static const s32 DeltaTable[16] = {
		 1, 2, 3, 4, 5, 6, 7, 8,
		-1,-2,-3,-4,-5,-6,-7,-8,
	};
	static const s32 ScaleStepTable[8] = {
		-1, -1, -1, -1, 2, 4, 6, 8,
	};

	// dt'=(A(N)+1)×S(N-1)÷8
	//	↓
	// dt'= 変化量 ×S(N-1)÷8
	// となり、スケールの1LSB分に対して、
	// 変化量をかけることにより差分を求めます。
	
	// 伸張 
	// dt = (変化量 * S(N-1)) / 8
	// ADPCM伸張におけるdt´を算出する際に小数点以下は全て残して計算してください。
	// ［有効桁数小数点以下３桁］
	// また、伸張データは、 Max=4095.875、Min=0となり、
	// Max値を上回る場合、Min値を下回る場合は前記の値となります。
	s32 scaled_delta = FIXED_MUL(FIXED_FROM_I(DeltaTable[adp_val]), mScaleVal);
	s32 dt = FIXED_DIV(scaled_delta, FIXED_FROM_I(8));
	mPcmVal = mPcmVal + dt;
	mPcmVal = CLAMP(mPcmVal, MinPcmVal, MaxPcmVal);
				
	// パラメータ更新 
	mScaleLv += ScaleStepTable[adp_val & 0x7];
	mScaleLv = CLAMP(mScaleLv, 0, 48);
	mScaleVal = FIXED_FROM_I(ScaleTable[mScaleLv]);

	s32 val_12bit = FIXED_TO_I(mPcmVal);			// 0-4095
	s32 output = (val_12bit - ADP_PCM_CENTER) * 16;	// 無音を0に、12bitから16bitへ 
	output = CUTOFF(output, -64, 64);				// 微小振動ノイズを除去
	output = CLAMP(output, -32768, 32767);			// 16bitクリップ 
	return ((s16)output);	
}

}	// c6230
}	// c62emu

