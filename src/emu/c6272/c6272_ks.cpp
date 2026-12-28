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
	// リードポインタ 
	mCurrentAddr[0] = 0;
	mCurrentAddr[1] = 0;

	// 転送間隔カウンタ 
	mDivCount[0] = 0;
	mDivCount[1] = 0;

	// 転送状態 
	mPrevReadEn[0] = false;
	mPrevReadEn[1] = false;

	// KBus制御 
	mLastSignal = 0;

	// 転送データ 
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
	// 受取先のクロックを刻む 
	if (mRcv) {
		mRcv->onTick(this);
	}

	// チャンネルごとに状態が違うため分ける 
	mLastSignal = 0;
	TickChannel(0);
	TickChannel(1);

}
//--------------------------------------------------------------------------------------------------
// onWriteMode
// Desc		: REG.50（KS再生モード）に書かれたときに呼ばれる。
//			: 1ラインの間に READ EN を 0→1 と続けて書くと、tick からは1のままに見えて、
//			: 立ち上がりを見落とす。0が書かれたことを、ここで覚えておく 
// Param	: 書かれた値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void KS::onWriteMode(u16 mode)
{
	if (!(mode & C6272_KS_MODE_READ_EN1)) {
		mPrevReadEn[0] = false;
	}
	if (!(mode & C6272_KS_MODE_READ_EN2)) {
		mPrevReadEn[1] = false;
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
// signal
// Desc		: バスステータス 
// Param	: なし 
// Return	: ステータス 
//--------------------------------------------------------------------------------------------------
u32 KS::signal()
{
	return (mLastSignal);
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

	// 転送が無効なら落とす 
	if (!readEn) {
		mPrevReadEn[chan] = false;
		return;
	}

	// レジスタ番号 
	u8 startReg	= (chan == 0) ? C6272_REG_KS_START0 : C6272_REG_KS_START1;
	u8 endReg	= (chan == 0) ? C6272_REG_KS_END0	: C6272_REG_KS_END1;
	u8 halfReg	= (chan == 0) ? C6272_REG_KS_HALF0	: C6272_REG_KS_HALF1;
	u8 crReg	= (chan == 0) ? C6272_REG_KS_CR0	: C6272_REG_KS_CR1;

	// READ ENの立ち上がりでリードポインタをロードする 
	// 転送間隔カウンタもリセット 
	if (!mPrevReadEn[chan]) {
		mCurrentAddr[chan] = mReg->readRegL(startReg) << 8;	// 下位8bitは0
		mDivCount[chan] = 0;
		mPrevReadEn[chan] = true;
	}

	u32 sig = KBUS_SIG_ACTIVE;

	// 2H/4H/8H/16H に一回転送する。 
	// カウンタが0のtickで転送するので立ち上がり直後に転送する 
	u32 div = (mode >> C6272_KS_MODE_DIV_SHIFT) & C6272_KS_MODE_DIV_MASK;
	bool transfer = (mDivCount[chan] == 0);
	if (++mDivCount[chan] >= (2 << div)) {
		mDivCount[chan] = 0;
	}

	// 転送 
	if (transfer) {
		sig |= KBUS_SIG_KICK;

		// KRAMから16bit（4サンプル分）取り出す 
		u32 page = mReg->getReg(C6272_REG_KRAM_PAGE) & C6272_KRAM_PAGE_SOP;
		u32 kaddr = mCurrentAddr[chan];
		u16 data = mBus->read(page ? 1 : 0, kaddr);
		mLastData[chan] = data;

		// リードポインタを進める。バンク内で回り込む 
		mCurrentAddr[chan] = (kaddr & 0x20000) | ((kaddr + 1) & 0x1ffff);

		// CRを取り出す 
		u32 cr = mReg->getReg(crReg);

		// ハーフアドレス到達判定 
		u32 halfAddr = mReg->readRegL(halfReg) << 6;	// 下位6bitは0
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

		// 終了アドレス到達判定。終了アドレスのワードまで読む。
		// CAUTION: 根拠は SDK のサンプル（mixplay）。リングバッファの最後のワードのアドレスを書いているので、
		// 手前で止めると、回り込むたびに1ワード（4サンプル）抜けて、そのあとの音がずれる 
		u32 endAddr = mReg->getReg(endReg) & 0x3ffff;
		if (kaddr == endAddr) {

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
				mCurrentAddr[chan] = mReg->readRegL(startReg) << 8;	// 下位8bitは0
			}
			else {

				// シーケンシャルバッファのときはは転送中止する 
				mode &= ~((chan == 0) ? C6272_KS_MODE_READ_EN1 : C6272_KS_MODE_READ_EN2);
				mReg->setReg(C6272_REG_KS_MODE, mode);
				mPrevReadEn[chan] = false;
			}
		}
	}

	// 状態セット 
	if (chan == 1) {
		sig <<= KS_KBUSSIG_SHIFT_CH1;
	}
	mLastSignal |= sig;
}

}	// c6272
}	// c62emu

