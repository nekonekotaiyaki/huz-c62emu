//--------------------------------------------------------------------------------------------------
// File		: c6273_memctrl.cpp
// Desc		: AURORA メモリコントローラー 
//--------------------------------------------------------------------------------------------------
#include "c6273_memctrl.h"
#include "c6273_reg.h"
#include "c6273_PE_reg.h"
#include "c6273_timing.h"
#include "common/logger.h"
#include <stdio.h>

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// MemoryController
// Desc		: コンストラクタ
// Param	: ラスタライザ
// Return	: なし
//--------------------------------------------------------------------------------------------------
MemoryController::MemoryController(IAurRasterizer *r)
{
	// 破棄しちゃダメ 
	mRasterizer = r;
	
	mPE = nullptr;
	mTexBuff = nullptr;
	mFrameControl = C6273_PE_FC_RESET;	// ハードリセット時の値 
	mReg = nullptr;
	mCmdFifo = nullptr;
	mCmtBusy = false;
	mCmtCycles = 0;
	mCmtPending = false;
	mCmtBank = 0;
	mCmtAddr = 0;
	mCmtRemain = 0;
	mRasterizer->attachTexture(this);
}
//--------------------------------------------------------------------------------------------------
// ~MemoryController
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
MemoryController::~MemoryController()
{
}
//--------------------------------------------------------------------------------------------------
// isWideMode
// Desc		: 320x200モードかどうか（PE control registerのWDM）
// Param	: なし
// Return	: 真=320x200
//			: 偽=256x240
//--------------------------------------------------------------------------------------------------
bool MemoryController::isWideMode()
{
	u16 control = mPE->control();
	if (control & C6273_PE_CR_WDM) {
		return (true);
	}
	return (false);
}


//--------------------------------------------------------------------------------------------------
// onFrameSync
// Desc		: Frame syncでのバッファスワップとクリア（固定フレームレートモード）
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onFrameSync(u16 dpctl, s32 shiftY)
{
	// 自動スワップは、frontとbackを入れ替える。
	// CAUTION: 自動スワップがframe control registerのBSLに従うかは、マニュアルに記述がない 
	Swap(dpctl, shiftY, C6273_PE_FC_BSL_SWAP);
}
//--------------------------------------------------------------------------------------------------
// onVblankStart
// Desc		: 垂直ブランクの開始。手動スワップ（SWV=1）を実行する 
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onVblankStart(u16 dpctl, s32 shiftY)
{
	if ((mFrameControl & C6273_PE_FC_SWP) && (mFrameControl & C6273_PE_FC_SWV)) {
		Swap(dpctl, shiftY, mFrameControl);
		mFrameControl &= ~C6273_PE_FC_SWP;
	}
}
//--------------------------------------------------------------------------------------------------
// onHblank
// Desc		: 水平ブランクの開始。手動スワップ（SWV=0）を実行する 
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::onHblank(u16 dpctl, s32 shiftY)
{
	// SWV=0は、次のHblankで切り替える。
	// TODO: Hblankスワップとクリアが、フレームシンクの自動スワップと重なったときは、
	//		フレームシンクのスワップとクリアは無視される（マニュアル）。未実装 
	if ((mFrameControl & C6273_PE_FC_SWP) && !(mFrameControl & C6273_PE_FC_SWV)) {
		Swap(dpctl, shiftY, mFrameControl);
		mFrameControl &= ~C6273_PE_FC_SWP;
	}
}
//--------------------------------------------------------------------------------------------------
// directWrite
// Desc		: Texture bufferへ書く。CPUバスからのダイレクトアクセス。
//			: アンパックモードは、1アクセスで1テクセル（下位9bit）。
//			: パックモードは、1アクセスで2テクセルの下位8bit（偶数番地が下位バイト、奇数番地が上位バイト）。
// Param	: バンク（CMT bank select register）
//			: 真=パックモード 
//			: 窓の先頭からのバイトオフセット 
//			: データ 
// Return	: 真=書いた 
//			: 偽=範囲外 
// CAUTION	: パックモードで書くとき、2つのテクセルのbit8は変えない（マニュアルに記述がない）
//--------------------------------------------------------------------------------------------------
bool MemoryController::directWrite(u32 bank, bool packed, u32 offset, u16 data)
{
	if (!packed) {
		u32 n = (offset >> 1) & 0xffff;
		return (writeTexel(bank, n & 0xff, n >> 8, data & 0x1ff));
	}
	u32 n = ((offset >> 1) & 0x7fff) * 2;
	for (u32 i = 0; i < 2; i++) {
		u16 cur;
		if (!readTexel(bank, (n + i) & 0xff, (n + i) >> 8, &cur)) {
			return (false);
		}
		u16 v = (cur & 0x100) | ((data >> (8 * i)) & 0xff);
		if (!writeTexel(bank, (n + i) & 0xff, (n + i) >> 8, v)) {
			return (false);
		}
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// directRead
// Desc		: Texture bufferから読む。CPUバスからのダイレクトアクセス 
// Param	: バンク（CMT bank select register）
//			: 真=パックモード 
//			: 窓の先頭からのバイトオフセット 
//			: 読んだデータの出力先 
// Return	: 真=読んだ 
//			: 偽=範囲外 
//--------------------------------------------------------------------------------------------------
bool MemoryController::directRead(u32 bank, bool packed, u32 offset, u16 *data)
{
	if (!packed) {
		u32 n = (offset >> 1) & 0xffff;
		return (readTexel(bank, n & 0xff, n >> 8, data));
	}
	u32 n = ((offset >> 1) & 0x7fff) * 2;
	u16 lo, hi;
	if (!readTexel(bank, n & 0xff, n >> 8, &lo) || !readTexel(bank, (n + 1) & 0xff, (n + 1) >> 8, &hi)) {
		return (false);
	}
	*data = (lo & 0xff) | ((hi & 0xff) << 8);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// onCmtKick
// Desc		: CMT byte count registerへの書き込み。コマンドマクロを起動する。
//			: 実行中なら、先行する動作が終わった直後に起動する（ペンディング）。
//			: ペンディング中に書いても、1回分にまとまる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::onCmtKick()
{
	if (mCmtBusy) {
		mCmtPending = true;
		mReg->setReg(C6273_REG_MSTAT, mReg->getReg(C6273_REG_MSTAT) | C6273_MSTAT_CMPND);
		return;
	}
	StartCmt();
}
//--------------------------------------------------------------------------------------------------
// abortCmt
// Desc		: コマンドマクロの転送を中断する。ペンディングも消える。割り込み（CMDONE）は立てない 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::abortCmt()
{
	mCmtBusy = false;
	mCmtPending = false;
	mCmtRemain = 0;
	mCmtCycles = 0;
	if (mReg) {
		mReg->setReg(C6273_REG_MSTAT, mReg->getReg(C6273_REG_MSTAT) & ~(C6273_MSTAT_CMBSY | C6273_MSTAT_CMPND));
	}
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::reset()
{
	mFrameControl = C6273_PE_FC_RESET;
	abortCmt();
}
//--------------------------------------------------------------------------------------------------
// onReceiveClock
// Desc		: 使える時間を受け取る。CMTの転送が使う 
// Param	: クロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::onReceiveClock(u32 cycles)
{
	mCmtCycles += (s32)cycles;
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 定期処理。コマンドマクロ（CMT）の転送を進める。
//			: テクスチャバッファのコマンド列を、Command FIFOへ1wordずつ積む。
//			: 1wordにつきC6273_CLK_CMT_WORDの時間がかかる。時間が足りなければ、次のクロックまで待つ。
//			: FIFOが満杯の間も待つ。待った時間と、転送がない間の時間は貯めない 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::process()
{
	while (mCmtBusy) {

		// 最後まで転送した 
		if (mCmtRemain == 0) {
			FinishCmt();
			continue;
		}

		// FIFOが満杯の間は待つ 
		if (mCmdFifo->isFull()) {
			mCmtCycles = 0;
			return;
		}

		// 時間が足りない。端数は次に持ち越す 
		if (mCmtCycles < (s32)C6273_CLK_CMT_WORD) {
			return;
		}

		u16 word;
		if (!ReadCmtWord(&word)) {
			// CAUTION: Texture bufferの範囲外を読んだときの動作は、マニュアルに記述がない。
			// ここでは、そこで転送を終える 
			mCmtRemain = 0;
			continue;
		}
		mCmdFifo->push(word);
		mCmtCycles -= (s32)C6273_CLK_CMT_WORD;
		mCmtRemain -= 2;
	}

	// 転送がない間の時間は貯めない 
	mCmtCycles = 0;
}
//--------------------------------------------------------------------------------------------------
// writeTexel
// Desc		: Texture bufferへ書く。PEからのアクセス 
// Param	: バンク 
//			: X座標 
//			: Y座標 
//			: データ（下位9bitを書く）
// Return	: 真=書いた 
//			: 偽=範囲外 
// TODO		: CPUのアクセスとの調停、Busyは、CPUを作るときにここに入れる 
//--------------------------------------------------------------------------------------------------
bool MemoryController::writeTexel(u32 bank, u32 x, u32 y, u16 data)
{
	if (!mTexBuff->writePixel(bank, x, y, data)) {
		return (false);
	}
	mRasterizer->onTextureWrite(bank);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// buffer
// Desc		: バンクのテクスチャバッファの先頭を返す。
// 			: ラスタライザーが、テクスチャのスナップショットを取るときに使う 
// Param	: バンク 
// Return	: バッファの先頭。実機のサイズの外のバンクはnullptr 
//--------------------------------------------------------------------------------------------------
const u16 *MemoryController::buffer(u32 bank)
{
	return (mTexBuff->bankData(bank));
}
//--------------------------------------------------------------------------------------------------
// readTexel
// Desc		: Texture bufferから読む。PEからのアクセス 
// Param	: バンク 
//			: X座標 
//			: Y座標 
//			: 読んだデータの出力先（9bit）
// Return	: 真=読んだ 
//			: 偽=範囲外 
//--------------------------------------------------------------------------------------------------
bool MemoryController::readTexel(u32 bank, u32 x, u32 y, u16 *data)
{
	const u16 *p = mTexBuff->readPixel(bank, x, y);
	if (!p) {
		return (false);
	}
	*data = *p & 0x1ff;
	return (true);
}

//--------------------------------------------------------------------------------------------------
// onFrameControl
// Desc		: PE frame control registerが書かれた
// Param	: 書かれた値 
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::onFrameControl(u16 value)
{
	// SWPが1なら、切替え要求。実行するまで保持する。
	// CAUTION: 実機はMCがビジーのときFrame control registerの書き込みを待たせる（Appendix A）が、未実装 
	mFrameControl = value;
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Swap
// Desc		: バッファの切替えとクリア 
// Param	: Display control register
//			: 垂直のずらし（EVB - VCE表示開始ラスター）
//			: frame control register
// Return	: なし
//--------------------------------------------------------------------------------------------------
void MemoryController::Swap(u16 dpctl, s32 shiftY, u16 frameControl)
{
	// 実機はここでTEとラスタライザの動作を中断し、PEは実行中の画素処理を終えて
	// アイドルになり、CPUのSRSTを待つ（未実装）。
	// DTTは未実装。BCM=10（テクスチャからのコピー。CWT）は、テクスチャのスナップショットを取って、
	// クリアとして積む（ラスタライザ）。
	// クリア値（clear color, clear Z）は、切替えを実行する時点の値が使われる（Appendix A）。
	// CAUTION: PE control、IC maskをいつ読むかは、マニュアルに記述がない。ここでは切替えの時点でラッチする。
	// CAUTION: 同じVblankで自動スワップと手動スワップが重なったときの動作は、マニュアルに記述がない。
	//			ここでは両方が呼ばれ、あとのframe controlが残る（クリア時間は2回引かれる）
	mRasterizer->swap(
		dpctl,
		mPE->control(),
		mPE->icMask(),
		mPE->clearZ(),
		mPE->clearColor(),
		mPE->clearMask(),
		mPE->clearTexture(),
		mPE->cwtXOffset(),
		mPE->cwtYOffset(),
		frameControl,
		shiftY);

	// バッファクリア（BCM=01）、テクスチャからのコピー（BCM=10。CWT）の時間をPEから引く。
	// Hidden clear（BCM=0、HCE=1）は、クリア動作の時間が0（Appendix B）。ここでは引かない。
	// CAUTION: CWTの時間も、約6ms（1.10）なので、BCM=01と同じにする。
	// TODO: DTTの時間 
	const u16 bcm = dpctl & C6273_DPCTL_BCM_MASK;
	if ((bcm == C6273_DPCTL_BCM1) || (bcm == C6273_DPCTL_BCM2)) {
		mPE->consumeClocks(PEClockKind::BufferClear, C6273_CLK_BUFFER_CLEAR);
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// StartCmt
// Desc		: コマンドマクロの動作を始める。バンク、先頭アドレス、バイト数は、この時点のレジスタ値 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::StartCmt()
{
	mCmtBank = mReg->getReg(C6273_REG_CMTBK) & C6273_CMTBK_MASK;
	mCmtAddr = mReg->getReg(C6273_REG_CMTSA);
	mCmtRemain = mReg->getReg(C6273_REG_CMTCNT);
	mCmtBusy = true;
	mReg->setReg(C6273_REG_MSTAT, mReg->getReg(C6273_REG_MSTAT) | C6273_MSTAT_CMBSY);
}
//--------------------------------------------------------------------------------------------------
// FinishCmt
// Desc		: コマンドマクロの動作を終える。CMDONEを立て、ペンディングがあれば、続けて起動する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::FinishCmt()
{
	mCmtBusy = false;
	u16 mstat = mReg->getReg(C6273_REG_MSTAT) & ~C6273_MSTAT_CMBSY;
	mReg->SET_IRQ(C6273_INT_CMDONE);

	if (mCmtPending) {
		mCmtPending = false;
		mstat &= ~C6273_MSTAT_CMPND;
		mReg->setReg(C6273_REG_MSTAT, mstat);
		StartCmt();
		return;
	}
	mReg->setReg(C6273_REG_MSTAT, mstat);
}
//--------------------------------------------------------------------------------------------------
// ReadCmtWord
// Desc		: Texture bufferから、コマンド列の1wordを読む。
//			: 下位8bitのみを使い、2番地で1word（リトルエンディアン）。バンク境界をまたげる 
// Param	: 読んだデータの出力先 
// Return	: 真=読んだ 
//			: 偽=範囲外 
//--------------------------------------------------------------------------------------------------
bool MemoryController::ReadCmtWord(u16 *word)
{
	u16 v = 0;
	for (u32 i = 0; i < 2; i++) {
		u16 d;
		if (!readTexel(mCmtBank, mCmtAddr & 0xff, mCmtAddr >> 8, &d)) {
			return (false);
		}
		v |= (u16)((d & 0xff) << (8 * i));

		// バンク境界（64K）をまたぐ 
		mCmtAddr++;
		if (mCmtAddr >= 0x10000) {
			mCmtAddr = 0;
			mCmtBank++;
		}
	}
	*word = v;
	return (true);
}
}	// c6273
}	// c62emu

