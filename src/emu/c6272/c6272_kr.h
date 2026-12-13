//--------------------------------------------------------------------------------------------------
// File		: c6272_kr.h
// Desc		: KING KR転送 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6272_KR_H__
#define	__C62EMU_C6272_KR_H__

#include "common/types.h"
#include "interface/ikbus.h"
#include "interface/ikbusreceiver.h"
#include "c6272_reg.h"

// CAUTION: 以下は資料に記述がなく、推測で決めた値 
// 1 -HSYNC の間に KR が送るワード数（上限。-REQR が落ちれば止まる）。
// 16bit/ワード。実機の転送レートはわからない 
#define	C6272_KR_WORDS_PER_HSYNC	(128)

// 転送開始ラスター(REG.42)と、HuC6271 が表示を始めるラスターの差を吸収する、KR 側のカウンタ補正。
// 表示開始(22ラスター目) = TSR + 14 になるよう、転送を TSR-2 ラスター目から始める。
// 資料では「ヘッダー検出から16ラスター後に表示」で、サンプル(MIXLIB)が TSR+14 で合っているため。
// 補正がハードウェアのどこにあるかは不明。HuC6271 側には持たせない 
#define	C6272_KR_TSR_OFFSET			(2)

// 事前読み出し（プリフェッチ）のワード数。-REQR が落ちた時点で KR が先読みしている 
#define	C6272_KR_PREFETCH_WORDS		(3)

namespace c62emu {
namespace c6272 {

class Kbus;	// 循環インクルードを防ぐ 
class KR : public IKbus {
public:
	KR(Register *r, Kbus *bus, IKbusReceiver *rcv);
	virtual ~KR();
	void tick();

	// IKbus
	virtual u32 fetch() override;
	virtual u32 signal() override;

private:
	u16 ReadNext();

	Register		*mReg;
	Kbus			*mBus;
	IKbusReceiver	*mRcv;

	u32	mAddr;							// KRAM リードアドレス（REG.41 から、転送開始ごとに再ロード）
	u16	mPipe[C6272_KR_PREFETCH_WORDS];	// 先読みしたワード 
	u32	mLastData;
	u32	mLastSignal;
};

}	// c6272
}	// c62emu

#endif	// __C62EMU_C6272_KR_H__

