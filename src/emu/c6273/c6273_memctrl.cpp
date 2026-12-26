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
#include <vector>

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
	mClearRemain = 0;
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
	// 水平ブランク期間中のバッファ切替えとクリアの期間中に、Frame syncのバッファ切替えが起こったときは、
	// Frame syncのバッファ切替えとクリアは無視される（3.6.9.6）。MCがクリア中（Busy）のときは受け付けない。
	// CAUTION: 無視するのはバッファ切替えとクリアだけで、Frame syncの割り込み、各ブロックの中断は、
	//			マニュアルに記述がないので、そのまま行う 
	if (isBufferClearBusy()) {
		return;
	}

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
	// クリアの期間中にFrame syncが起こったときは、
	// Frame syncのバッファ切替えとクリアは無視される（onFrameSync）。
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
	mClearRemain = 0;
	abortCmt();

	// DTTの保留は、書かずに捨てる（チケットを解放するため、読むだけ読む）
	std::vector<u16> dummy(256 * 256);
	while (!mDttPending.empty()) {
		mRasterizer->fetchCopy(mDttPending.front().ticket, dummy.data());
		mDttPending.pop_front();
	}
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

	// バッファクリアは、MCがスワップのあとに行う。終わるまでBuffer Clear Busy 
	mClearRemain = (mClearRemain > cycles) ? (mClearRemain - cycles) : 0;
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
// Note		: CPUのダイレクトアクセスとの調停は、していない（Core::writeToTBuff()のCAUTION）
//--------------------------------------------------------------------------------------------------
bool MemoryController::writeTexel(u32 bank, u32 x, u32 y, u16 data)
{
	SettleBank(bank);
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
	SettleBank(bank);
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
	// 書き込みを待たせるのはPE側（isBlocked）。ここへ来る時点で、前の切替えは終わっている
	mFrameControl = value;
}
//--------------------------------------------------------------------------------------------------
// isFrameControlBusy
// Desc		: MCのBusy信号。切替え要求（SWP）が、実行されるまで真 
// Param	: なし 
// Return	: 真ならビジー 
//--------------------------------------------------------------------------------------------------
bool MemoryController::isFrameControlBusy()
{
	return ((mFrameControl & C6273_PE_FC_SWP) != 0);
}
//--------------------------------------------------------------------------------------------------
// isBufferClearBusy
// Desc		: MCのBuffer Clear Busy信号（MSTAT: BCBSY）。バッファクリアの期間中、真 
// Param	: なし 
// Return	: 真ならビジー 
//--------------------------------------------------------------------------------------------------
bool MemoryController::isBufferClearBusy()
{
	return (mClearRemain > 0);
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
	// TE、ラスタライザ、PEのアイドル状態、スプライトとCMTの中断は、Frame syncでCore::OnFrameSync()が行う。
	// DTT（Display to Texture copy）は、swap()のあと、新しくbackになった面を、ラスタライザへコピーさせる。
	// BCM=10（テクスチャからのコピー。CWT）は、テクスチャのスナップショットを取って、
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
	// CWTの時間は約6ms（1.10）で、BCM=01と同じ。
	// DTTの時間は、マニュアルに記述がない。クリアと同じにする（仕様の決定）。クリアと重なるときも、1回分 
	const u16 bcm = dpctl & C6273_DPCTL_BCM_MASK;
	const bool dtt = ((dpctl & C6273_DPCTL_DTT) != 0) && (bcm != C6273_DPCTL_BCM2);
	if (dtt) {
		BeginDtt(mPE->clearTexture(), mPE->cwtXOffset(), mPE->cwtYOffset(), mPE->control(), mPE->icMask());
	}
	if ((bcm == C6273_DPCTL_BCM1) || (bcm == C6273_DPCTL_BCM2) || dtt) {
		mPE->consumeClocks(PEClockKind::BufferClear, C6273_CLK_BUFFER_CLEAR);
		mClearRemain = C6273_CLK_BUFFER_CLEAR;
	}
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// BeginDtt
// Desc		: DTT（Display to Texture copy）を始める。スワップのあと、新しくbackになった面のDisplay buffer
//			: （スワップ前のfront）のコピーを、ラスタライザへ命令して、保留にする。待たない。
//			: コピーは、保留したバンクに触るとき、またはフレームの終わりに終わっていたときに、
//			: Texture bufferへ書く（FinishDtt）。保留は2つまで。満杯なら、いちばん古いものを先に確定する。
//			: バンクグループ、オフセットは、CWTと同じ（3.6.9.12）。BCM=10のときは、DTTは無効（呼ばない）。
//			: 同じバンクへのDTTが続くときは、保留した順に確定するので、あとのものが勝つ。
// Param	: PE clear texture select register 
//			: PE CWT X offset register 
//			: PE CWT Y offset register 
//			: PE control register 
//			: PE I-C mask register 
// Return	: なし 
// CAUTION	: コピーする元は、ラスタライザがいま持っている内容。1回のdispatchの間にスワップが2回以上あるときは、
//			  元の面がまだ描き終わっていないことがある（ラスタライザが警告する）。
// CAUTION	: ISFTはCWTの指定で、DTTでは使わない。書き込みは、コピー元の画素(X, Y)をテクセル(X + XOFST, Y + YOFST)へ。
//			  グループを越えたとき、WE=1なら折り返し、WE=0なら書かない（3.6.9.12）。
//			  バンク数の外のバンクへは書かない。
//			: 320x200モードも、バンクは256x256として扱う（仕様の決定） 
//--------------------------------------------------------------------------------------------------
void MemoryController::BeginDtt(u16 clearTexture, u16 cwtX, u16 cwtY, u16 peControl, u16 icMask)
{
	if (mDttPending.size() >= 2) {
		FinishDtt(mDttPending.front());
		mDttPending.pop_front();
	}
	const s32 ticket = mRasterizer->copyDisplay();
	if (ticket < 0) {
		C62EMU_LOG_ERROR("c6273", "MemoryController::BeginDtt(): failed to copy the display buffer. DTT was dropped.");
		return;
	}
	DTT_PENDING p = {};
	p.ticket = ticket;
	p.bank = clearTexture & 0x1f;
	const u32 xbs = (cwtX >> 13) & 3;
	p.bw = (xbs == 1) ? 1 : (xbs == 2) ? 2 : 4;
	p.bh = ((cwtY & (1 << 13)) != 0) ? 1 : 2;
	p.xOffset = cwtX;
	p.yOffset = cwtY;
	p.icMask = icMask;
	p.pack = (peControl & C6273_PE_CR_C12M) == 0;
	p.wide = (peControl & C6273_PE_CR_WDM) != 0;
	for (u32 cy = 0; cy < p.bh; cy++) {
		for (u32 cx = 0; cx < p.bw; cx++) {
			const u32 n = p.bank + cy * 4 + cx;
			if (n < C6273_TBUFF_BANK_MAX) {
				p.banks |= (1u << n);
			}
		}
	}
	mDttPending.push_back(p);
}
//--------------------------------------------------------------------------------------------------
// SettleBank
// Desc		: バンクに触る前に呼ぶ。そのバンクへ書く保留中のDTTがあれば、確定する。
//			: 保留した順に確定するので、そのバンクへ書く最後の保留までを、古いものから確定する。
//			: GPUのコピーが終わっていなければ、ここで待つ 
// Param	: バンク 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::SettleBank(u32 bank)
{
	if (mDttPending.empty() || (bank >= C6273_TBUFF_BANK_MAX)) {
		return;
	}
	s32 last = -1;
	for (size_t i = 0; i < mDttPending.size(); i++) {
		if (mDttPending[i].banks & (1u << bank)) {
			last = (s32)i;
		}
	}
	for (s32 i = 0; i <= last; i++) {
		FinishDtt(mDttPending.front());
		mDttPending.pop_front();
	}
}
//--------------------------------------------------------------------------------------------------
// settle
// Desc		: ITextureSource。ラスタライザが、スナップショットを取る、または使い回す前に呼ぶ 
// Param	: バンク 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::settle(u32 bank)
{
	SettleBank(bank);
}
//--------------------------------------------------------------------------------------------------
// pollDtt
// Desc		: 保留中のDTTのうち、GPUのコピーが終わっているものを、古い順に確定する。待たない 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::pollDtt()
{
	while (!mDttPending.empty() && mRasterizer->copyDone(mDttPending.front().ticket)) {
		FinishDtt(mDttPending.front());
		mDttPending.pop_front();
	}
}
//--------------------------------------------------------------------------------------------------
// FinishDtt
// Desc		: DTTを確定する。コピーしたDisplay bufferを読み（終わっていなければ待つ）、
//			: 色を（C12M=0なら9bitへパックして）Texture bufferへ書く。書いたバンクの版数を進める。
//			: コピーの画素は、物理256x256。320x200モードは、論理座標から物理の位置へ直して読む 
// Param	: 保留 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void MemoryController::FinishDtt(const DTT_PENDING &p)
{
	std::vector<u16> src(256 * 256);
	if (!mRasterizer->fetchCopy(p.ticket, src.data())) {
		C62EMU_LOG_ERROR("c6273", "MemoryController::FinishDtt(): failed to read the copy. DTT was dropped.");
		return;
	}
	const u32 width = p.wide ? 320 : 256;
	const u32 height = p.wide ? 200 : 240;
	const u32 gw = p.bw * 256;
	const u32 gh = p.bh * 256;
	u32 touched = 0;
	for (u32 y = 0; y < height; y++) {
		for (u32 x = 0; x < width; x++) {

			// 論理座標の画素の、物理の位置。320x200モードのx>=256は、行を折り返して並べてある 
			u32 px = x;
			u32 py = y;
			if (x >= 256) {
				px = (x - 256) + (y % 4) * 64;
				py = y / 4 + 200;
			}
			u32 sx = x + (p.xOffset & 0x1ff);
			u32 sy = y + (p.yOffset & 0xff);
			if (sx >= gw) {
				if ((p.xOffset & 0x8000) == 0) {
					continue;
				}
				sx %= gw;
			}
			if (sy >= gh) {
				if ((p.yOffset & 0x8000) == 0) {
					continue;
				}
				sy %= gh;
			}
			const u32 bank = p.bank + (sy >> 8) * 4 + (sx >> 8);
			const u16 color = src[py * 256 + px] & 0xfff;
			const u16 texel = p.pack ? mPE->packColor(color, p.icMask) : (u16)(color & 0x1ff);
			if (bank < C6273_TBUFF_BANK_MAX && mTexBuff->writePixel(bank, sx & 255, sy & 255, texel)) {
				touched |= (1u << bank);
			}
		}
	}
	for (u32 b = 0; b < C6273_TBUFF_BANK_MAX; b++) {
		if (touched & (1u << b)) {
			mRasterizer->onTextureWrite(b);
		}
	}
}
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

