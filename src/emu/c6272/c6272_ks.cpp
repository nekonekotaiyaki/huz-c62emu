//--------------------------------------------------------------------------------------------------
// File		: c6272_ks.cpp
// Desc		: KING KS転送
//--------------------------------------------------------------------------------------------------
#include "c6272_ks.h"
#include "c6272_kbus.h"

namespace c62emu {
namespace c6272 {

//--------------------------------------------------------------------------------------------------
// KS
// Desc		: コンストラクタ 
// Param	: レジスタ 
//			: K-Bus
//			: K-Busレシーバー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KS::KS(Register *r, Kbus *bus, IKbusReceiver *rcv)
{
	mCurrentAddr[0] = 0;
	mCurrentAddr[1] = 0;
	mPrevReadEn[0] = false;
	mPrevReadEn[1] = false;
	mLastStatus = 0;
	mLastData[0] = 0;
	mLastData[1] = 0;

	// 破棄しちゃだめ 
	mReg = r;
	mBus = bus;
	mRcv = rcv;
}
//--------------------------------------------------------------------------------------------------
// ~KS
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
KS::~KS()
{
}
//--------------------------------------------------------------------------------------------------
// tick
// Desc		: 処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KS::tick()
{
	mLastStatus = 0;

	// チャンネルごとに状態が違うため分ける 
	TickChannel(0);
	TickChannel(1);

	// 受取先のクロックを刻む 
	if (mRcv) {
		mRcv->onTick(this);
	}
}
//--------------------------------------------------------------------------------------------------
// fetch
// Desc		: KRAMフェッチ 
// Param	: なし 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u32 KS::fetch()
{
	u32 data = (mLastData[1] << 16) | mLastData[0];
	return (data);
}
//--------------------------------------------------------------------------------------------------
// status
// Desc		: バスステータス 
// Param	: なし 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
u32 KS::status()
{
	return (mLastStatus);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// TickChannel
// Desc		: チャンネルごとの処理 
// Param	: チャンネル番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KS::TickChannel(s32 chan)
{
	u32 mode = mReg->getReg(C6272_REG_KS_MODE);
	bool readEn = (mode & ((chan == 0) ? C6272_KS_MODE_READ_EN1 : C6272_KS_MODE_READ_EN2)) != 0;
	u32 st = 0;

	if (readEn) {
		st |= KS_BUSSTAT_ACTIVE;

		// レジスタ番号 
		u8 startReg	= (chan == 0) ? C6272_REG_KS_START0 : C6272_REG_KS_START1;
		u8 endReg	= (chan == 0) ? C6272_REG_KS_END0	: C6272_REG_KS_END1;
		u8 halfReg	= (chan == 0) ? C6272_REG_KS_HALF0	: C6272_REG_KS_HALF1;
		u8 crReg	= (chan == 0) ? C6272_REG_KS_CR0	: C6272_REG_KS_CR1;

		// READ EN の0->1の立ち上がりでリードポインタをスタートアドレスからロードする 
		if (!mPrevReadEn[chan]) {
			mCurrentAddr[chan] = mReg->getReg(startReg) & ~0xff;	// 下位8bitは0
		}

		// KRAMから16bit（4サンプル分）取り出す 
		u32 kaddr = mCurrentAddr[chan];
		u16 data = mBus->read(kaddr);
		mLastData[chan] = data;

		// リードポインタを進める 
		mCurrentAddr[chan] = kaddr + 1;

		// CRを取り出す 
		u32 cr = mReg->getReg(crReg);

		// ハーフアドレス到達判定 
		u32 halfAddr = mReg->getReg(halfReg) & ~0x3f;	// 下位6bitは0
		if (mCurrentAddr[chan] == halfAddr) {

			// 割り込み許可チェック 
			if (cr & C6272_KS_CR_BUF_HALF) {
				mReg->SET_SR_STAT_IRQ_SOUND();	// サウンドバッファ割り込み発生 
			}

			// KSステータスレジスタ更新 
			u32 ksStat = mReg->getReg(C6272_REG_KS_STAT);
			ksStat |= ((chan == 0) ? C6272_KS_STAT_HALF1 : C6272_KS_STAT_HALF2);
			mReg->setReg(C6272_REG_KS_STAT, ksStat);
		}

		// 終了アドレス到達判定  
		u32 endAddr = mReg->getReg(endReg);
		if (mCurrentAddr[chan] == endAddr) {

			// 割り込み許可チェック 
			if (cr & C6272_KS_CR_BUF_END) {
				mReg->SET_SR_STAT_IRQ_SOUND();	// サウンドバッファ割り込み発生 
			}

			// KSステータスレジスタ更新 
			u32 ksStat = mReg->getReg(C6272_REG_KS_STAT);
			ksStat |= ((chan == 0) ? C6272_KS_STAT_END1 : C6272_KS_STAT_END2);
			mReg->setReg(C6272_REG_KS_STAT, ksStat);

			// リングバッファかどうか 
			if (cr & C6272_KS_CR_RING_BUF) {

				// リードポインタにスタートアドレスを再ロード 
				mCurrentAddr[chan] = mReg->getReg(startReg) & ~0xff;
			}
			else {

				// シーケンシャルバッファのときはは転送中止する 
				mode &= ~((chan == 0) ? C6272_KS_MODE_READ_EN1 : C6272_KS_MODE_READ_EN2);
				mReg->setReg(C6272_REG_KS_MODE, mode);
				readEn = false;
			}
		}

		// 状態セット 
		mPrevReadEn[chan] = readEn;
		if (chan == 1) {
			st <<= KS_BUSSTAT_SHIFT_CH1;
		}
		mLastStatus |= st;
	}
}

}	// c6272
}	// c62emu

