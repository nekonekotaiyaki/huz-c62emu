//--------------------------------------------------------------------------------------------------
// File		: c6273_core.cpp
// Desc		: AURORA コア 
//--------------------------------------------------------------------------------------------------
#include "c6273_core.h"
#include "c6273_timing.h"
#include "emu/clock_timing.h"
#include <stdio.h>
#include <math.h>

// タイミングレジスタのフィールド（HTIMとVTIMは同じ配置）
#define	TIM_SBLANK(r)	(((r) & C6273_HTIM_SHB_MASK) >> 7)	// SHB / SVB
#define	TIM_EBLANK(r)	((r) & C6273_HTIM_EHB_MASK)			// EHB / EVB

// ブランク開始までの追加クロック（マニュアルのi）。
// 256x240モードは6、320x200モード(WDM=1)は7 
#define	TIM_H_I(wide)	((wide) ? 7 : 6)

// VCEの表示が始まるドット。HSYNCから数える（HuC6261のマニュアルの、EHBの推奨値から）。
// 7MHzの推奨値は82〜103。82で320ドットが左端に、103で右端に付く（VCEの表示は341.33ドット）
#define	VCE_LEFT_5MHZ	(61)
#define	VCE_LEFT_7MHZ	(82)

// FSC=0のときのVBlank数 
#define	FSC_ZERO_COUNT	(64)

// スプライト描画のテスト（1で有効）。TestSpriteInitがSCTを置き、スワップの前にTestSpriteが起動する 



namespace c62emu {
namespace c6273 {


//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ 
// Param	: ラスタライザー  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::Core(IAurRasterizer *r)
{
	// 破棄しちゃダメ 
	mRasterizer = r;
	
	mTexPacked = new TexPort(this, true);
	mTexUnpacked = new TexPort(this, false);
	mReg = new Register();
	mCmdFifo = new CmdFifo(mReg);
	mPixelFifo = new PixelFifo();
	mTexBuff = new TextureBuffer();
	mMemCtrl = new MemoryController(mRasterizer);
	mMemCtrl->attachTextureBuffer(mTexBuff);
	mMemCtrl->attachCommandMacro(mReg, mCmdFifo);
	mCmdBus = new CmdBus(mReg, mCmdFifo, mPixelFifo, mRasterizer, mMemCtrl);
	mSprite = new SpriteController(mReg, mMemCtrl, mRasterizer);
	
	// 内部カウンタ 
	mDot = 0;
	mRaster = 0;
	mRasterHit = false;
	mUse7MHz = false;
	mHtim = 0;
	mVtim = 0;
	mVblRemain = 0;

	// 割り込み 	
	mIrq = nullptr;
	mIrqOut = false;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
	delete mTexPacked;
	delete mTexUnpacked;
	delete mSprite;
	delete mCmdBus;
	delete mMemCtrl;
	delete mTexBuff;
	delete mPixelFifo;
	delete mCmdFifo;
	delete mReg;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	mReg->setReg(C6273_REG_CFIFO, 0x0000);
	mReg->setReg(C6273_REG_CFST, 0x0000);
	mReg->setReg(C6273_REG_CFCTL, 0x0205);
	mReg->setReg(C6273_REG_IMSK, 0x0000);
	mReg->setReg(C6273_REG_HTIM, 0x94a9);
	mReg->setReg(C6273_REG_VTIM, 0x8193);
	mReg->setReg(C6273_REG_SPCLIPL, 0x0000);
	mReg->setReg(C6273_REG_SPCLIPT, 0x00ff);
	mReg->setReg(C6273_REG_SPCLIPR, 0x0000);
	mReg->setReg(C6273_REG_SPCLIPB, 0x00ff);
	mReg->setReg(C6273_REG_MSTAT, 0x0000);
	mReg->setReg(C6273_REG_ESTAT, 0x0000);	// 0x00XXと記述あり。不明 
	mReg->setReg(C6273_REG_DPCTL, 0x1200);
	mReg->setReg(C6273_REG_SCTL, 0x0000);
	mReg->setReg(C6273_REG_CFG, C6273_CFG_TSZ1);
	mReg->setReg(C6273_REG_TECC, 0x0000);
	mReg->setReg(C6273_REG_RHIT, 0x0000);
	mReg->setReg(C6273_REG_MTST, 0x0000);

	// Texture bufferは16枚（TSZ=01）。
	// バッファは常に最大（32枚）を確保してあり、
	// サイズの外へのアクセスは、Texture bufferがエラーにする 
	mTexBuff->setBankCount(16);


	// 内部カウンタはクリアする。HTIM、VTIMのラッチはレジスタに従う 
	mDot = 0;
	mRaster = 0;
	mRasterHit = (mRaster == (s32)mReg->getReg(C6273_REG_RHIT));
	mVblRemain = 0;
	mHtim = mReg->getReg(C6273_REG_HTIM);
	mVtim = mReg->getReg(C6273_REG_VTIM);

	// デバイスリセット 
	mCmdFifo->reset();
	mCmdBus->reset();
	mMemCtrl->reset();
	mSprite->reset();

	// ステータスとマスクが決まったので、割り込み出力に反映する 
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onClock
// Desc		: クロック。FIFOをはさんだ段どうしが、交互に進むように、短く刻んで渡す（C6273_CLK_STEP）
// Param	: サイクル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onClock(u32 cycles)
{
	while (cycles > 0) {
		u32 step = (cycles < C6273_CLK_STEP) ? cycles : C6273_CLK_STEP;
		cycles -= step;

		// コマンドマクロの転送（FIFOへ積む）が先。そのあと、時間を渡して、あとはバスに任せる 
		mMemCtrl->onReceiveClock(step);
		mMemCtrl->process();
		mSprite->onReceiveClock(step);
		mSprite->process();
		mCmdBus->onReceiveClock(step);
		mCmdBus->process();
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onDotClock
// Desc		: ドットクロック 
// Param	: サイクル数 
// Retuen	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onDotClock(u32 cycles)
{
	// cyclesはVCEの1ラスター分のドット数。HSYNCの立ち下がりから数える。
	// ブランク開始(SHB+i)を跨いだら水平ブランク割り込み発生 
	mUse7MHz = (cycles == C62EMU_CLOCK_DCLK_320);
	u32 blankStart = BlankStart();
	u32 prev = mDot;
	mDot += cycles;
	if ((prev < blankStart) && (mDot >= blankStart)) {
		mReg->SET_IRQ(C6273_INT_HBL);
		OnHblank();
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onHsync
// Desc		: 水平同期。VCEから、ラスターの表示期間が終わるごとに呼ばれる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onHsync()
{
	// ブランク開始に届いていなければ、ここで拾う 
	if (mDot < BlankStart()) {
		mReg->SET_IRQ(C6273_INT_HBL);
	}

	// 水平同期割り込み 
	mReg->SET_IRQ(C6273_INT_HSY);

	// 次のラスターは同期から数え直す。 
	// HTIMは次のHSYNCから有効 
	mDot = 0;
	mHtim = mReg->getReg(C6273_REG_HTIM);

	// VSYNCのパルスは1ラスタで終わるとする。 
	// CAUTION: パルス幅はマニュアルに記述がない 
	u16 MSTAT = mReg->getReg(C6273_REG_MSTAT);
	mReg->setReg(C6273_REG_MSTAT, (u16)(MSTAT & ~C6273_MSTAT_VSY));

	// 垂直 
	mRaster++;
	UpdateVblank();

	// Raster hit。ラスターカウンタが、RHCと一致したら割り込み 
	CompareRasterHit(true);

	// 次のラスターで読むfrontなどをラッチする 
	mRasterizer->latchRaster((s32)mRaster - C62EMU_VIDEO_TOP_LINE, ShiftX());
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onVsync
// Desc		: 垂直同期。VCEから、同期パルスの先頭（ラスター0）で呼ばれる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onVsync()
{
	// 垂直を数え直す。VTIMは次のVSYNCから有効 
	mRaster = 0;
	mVtim = mReg->getReg(C6273_REG_VTIM);

	// Raster hit。VSYNCによるカウンタのリセットと、比較器の一致への移行が同時になるので、
	// 第0ラスターでは割り込みは発生しない（マニュアル） 
	CompareRasterHit(false);

	// VSYNC 
	u16 MSTAT = mReg->getReg(C6273_REG_MSTAT);
	mReg->setReg(C6273_REG_MSTAT, (u16)(MSTAT | C6273_MSTAT_VSY));
	mReg->SET_IRQ(C6273_INT_VSY);
	UpdateVblank();

	// ラスター0で読むfrontなどをラッチする 
	mRasterizer->latchRaster((s32)mRaster - C62EMU_VIDEO_TOP_LINE, ShiftX());

	// 前のフレームで積んだRead pixelの結果が読み戻してあれば、読み出しを促す 
	if (mRasterizer->hasReadBack()) {
		mReg->SET_IRQ(C6273_INT_RBDONE);
	}
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータ転送。1画面分を作る 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::kickVideo()
{
	mRasterizer->dispatch();

	// フレームの終わり。DTTのコピーが終わっていれば、Texture bufferへ確定する（待たない）
	mMemCtrl->pollDtt();
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: レジスタ書き込み 
// Param	: レジスタ番号 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeReg(u32 no, u16 data)
{
	// 範囲外は無視 
	if (no >= C6273_REG_RASTERIZER0 + 64) {
		return;
	}
	// リードオンリー、ライトオンリーのレジスタ。
	// CAUTION: TE code address（R/O）は、TEのマイクロコードの実行アドレス、Rasterizer registers
	// （W/O、64本）は、ラスタライザの入力レジスタで、実機にはある。どちらも内部の動作を再現できないため、
	// エミュレータでは定義しなかった。書き込みは無視する 
	if ((no == C6273_REG_ESTAT) || (no == C6273_REG_TECA) ||
		((no >= C6273_REG_RASTERIZER0) && (no < C6273_REG_RASTERIZER0 + 64))) {
		return;
	}

	// Result register[0..15]はリードオンリー 
	if ((no >= C6273_REG_RES0) && (no <= C6273_REG_RES15)) {
		return;
	}

	// 書き込めないビットは、変えない。CMTのレジスタは、使わないビットが読み出し時に常に0 
	switch (no) {
	case C6273_REG_MSTAT:
		data = (u16)((data & ~C6273_MSTAT_RO_MASK) | (mReg->getReg(no) & C6273_MSTAT_RO_MASK));
		break;
	case C6273_REG_CMTBK:
		data &= C6273_CMTBK_MASK;
		break;
	case C6273_REG_CMTSA:
	case C6273_REG_CMTCNT:
		data &= 0xfffe;
		break;
	case C6273_REG_SCTAH:
		data &= 0x07ff;
		break;
	case C6273_REG_SPCLIPL:
	case C6273_REG_SPCLIPR:
		data &= 0x01ff;
		break;
	case C6273_REG_SPCLIPT:
	case C6273_REG_SPCLIPB:
		data &= 0x00ff;
		break;
	case C6273_REG_RHIT:
		data &= 0x01ff;
		break;
	case C6273_REG_TECC:
		data &= C6273_TECC_TEHLD;	// TEHLDだけ（bit15..1は常に0） 
		break;
	case C6273_REG_IMSK:
	case C6273_REG_ICLR:
	case C6273_REG_ISTAT:
		data &= 0xfffe;		// bit0は未使用（zero） 
		break;
	}
	mReg->setReg(no, data);

	switch (no) {

	// command fifo port。コマンドマクロ実行中の書き込みは、無視される 
	case C6273_REG_CFIFO:
		if (!(mReg->getReg(C6273_REG_MSTAT) & C6273_MSTAT_CMBSY)) {
			mCmdFifo->push(data);
		}
		break;

	// CMT byte count。書き込みで、コマンドマクロが起動する 
	case C6273_REG_CMTCNT:
		mMemCtrl->onCmtKick();
		break;

	// Sprite control。書き込みで、スプライト描画が起動する 
	case C6273_REG_SPCTL:
		mSprite->kick();
		break;

	// Interrupt clear（W/O）。1を書いたビットを、Interrupt statusから0にする 
	// CAUTION: 同一サイクル内のセットとクリアの優先順位は、マニュアル（2.3.8）に記述がある。
	//          1. Interrupt status registerへの書き込みによるセット、クリア
	//          2. ハード的な各種要因による割り込みの発生
	//          3. Interrupt clear registerへの書き込みによるクリア
	//          エミュレータは、レジスタの書き込みと要因の発生を別々に処理するため、
	//          同一サイクルの衝突は起きない。優先順位は再現していない 
	case C6273_REG_ICLR:
		mReg->setReg(C6273_REG_ISTAT, (u16)(mReg->getReg(C6273_REG_ISTAT) & ~data));
		mReg->setReg(C6273_REG_ICLR, 0x0000);
		break;

	// Raster hit。書き込んだ時点から有効。書いた値が、いまのラスターと一致すれば、割り込みが発生する 
	case C6273_REG_RHIT:
		CompareRasterHit(true);
		break;

	// status control reg
	case C6273_REG_SCTL:		

		// HRST: 全レジスタを電源投入時の戻す 
		if (data & C6273_SCTL_HRST) {
			reset();
		}
		else {
			// SRST: メモリーコントローラ部を除く全ステートマシンとFIFOの内容をクリア。
			// プログラマブルなレジスタ内容（CFCTL等）は変更しない。  
			//
			// CAUTION: 実機ではHRST後500ns(10サイクル)・SRST後300ns(6サイクル)の間、
			// コマンド発行およびメモリーマップレジスタへのアクセスをしてはいけない。
			// この期間にアクセスした場合の実機の挙動はマニュアルで規定されていない
			// （ソフトウェア側への注意書きであり、正解の挙動が定義されていない）ため、
			// このエミュレータでは意図的に再現していない。FPGA化などハードウェア実装時は
			// 実際にこの待ち時間が生じる点に留意すること 
			mCmdFifo->reset();
			mCmdBus->restart();
			mSprite->abort();
			// CAUTION: CMTの転送は、Command FIFOへ流すコマンドの転送系統なので、SRSTで一緒に中断する。
			// メモリーコントローラー本体（スワップ、クリア、Busy）は、SRSTの影響を受けない（マニュアル）。
			// CMTの中断がSRSTの対象かは、マニュアルに明記がない 
			mMemCtrl->abortCmt();
		}
		break;
	}

	// ステータスのクリア、マスクの変更、RHITによる割り込みを、割り込み出力に反映する 
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// setIrqLine
// Desc		: 割り込み要求線をつなぐ。今の状態をすぐに伝える
// Param	: 要求線（破棄しない）。nullptr で外す
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setIrqLine(IIrqLine *irq)
{
	mIrq = irq;
	mIrqOut = isIrqAsserted();
	if (mIrq) {
		mIrq->setIrq(mIrqOut);
	}
}
//--------------------------------------------------------------------------------------------------
// isIrqAsserted
// Desc		: 割り込み出力の状態。Interrupt statusのビットは、マスクに関わらず立つ。
//			: 割り込みを発生するのは、Interrupt maskで1を書いたビットだけ 
// Param	: なし 
// Return	: 割り込み出力があれば真 
//--------------------------------------------------------------------------------------------------
bool Core::isIrqAsserted()
{
	return ((mReg->getReg(C6273_REG_ISTAT) & mReg->getReg(C6273_REG_IMSK)) != 0);
}
//--------------------------------------------------------------------------------------------------
// readReg
// Desc		: レジスタ読み出し 
// Param	: レジスタ番号 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::readReg(u32 no)
{
	// 範囲外は0 
	if (no >= C6273_REG_RASTERIZER0 + 64) {
		return (0);
	}
	// RDBKが読まれたら、Read pixelの結果を、積んだ順に1つ進める。結果がなければ、前の値のまま。
	// CAUTION: 1回読むごとに1つ進むのは、CPUを作るときに、実機の動きに合わせて見直す 
	if (no == C6273_REG_RDBK) {
		u16 value;
		if (mRasterizer->pullReadBack(&value)) {
			mReg->setReg(C6273_REG_RDBK, value);

			// 次の結果が残っていれば、次のデータがセットされたものとして、RBDONEをもう一度立てる。
			// 読み戻しのFIFOは、実機にはない。GPUを待たずにフレーム単位で描くため、結果を1フレーム遅れで
			// まとめて返すエミュレータの都合である。実機は、Read pixelの実行時にRDBKへセットされ、
			// RBDONEが立つ。ここでは、その「1つセットされるたびに通知」を、積んだ順に再現する 
			if (mRasterizer->hasReadBack()) {
				mReg->SET_IRQ(C6273_INT_RBDONE);
			}
			UpdateIrq();
		}
	}
	// Busy。読んだ時点の内部状態から作る。レジスタには保持しない 
	if (no == C6273_REG_MSTAT) {
		u16 busy = 0;
		if (mCmdBus->isTeBusy()) {
			busy |= C6273_MSTAT_TEBSY;
		}
		if (mCmdBus->isRzBusy()) {
			busy |= C6273_MSTAT_RZBSY;
		}
		if (!mPixelFifo->isEmpty()) {
			busy |= C6273_MSTAT_PBSY;
		}
		if (mMemCtrl->isBufferClearBusy()) {
			busy |= C6273_MSTAT_BCBSY;
		}
		if (mSprite->isBusy()) {
			busy |= C6273_MSTAT_SBSY;
		}
		if (isMemoryBusy()) {
			busy |= C6273_MSTAT_MBSY;
		}
		return ((u16)(mReg->getReg(no) | busy));
	}
	// TE code address（R/O）、Rasterizer registers（W/O）。
	// CAUTION: 実機にはあるが、再現できないためエミュレータでは定義しなかった（書き込み側と同じ）。
	// 読み出しは0とする 
	if ((no == C6273_REG_TECA) ||
		((no >= C6273_REG_RASTERIZER0) && (no < C6273_REG_RASTERIZER0 + 64))) {
		return (0);
	}
	// Error status。各モジュールの内部ステートを、ラッチなしで直接見せる。読んだ時点の状態から作る 
	if (no == C6273_REG_ESTAT) {
		u16 estat = 0;

		// Sprite。CAUTION: 内部ステートの状態機械はない。動作中は5（DRAWING）、それ以外は0（STANBY）とする 
		if (mSprite->isBusy()) {
			estat |= (u16)(((C6273_SPSTAT_BUSY | C6273_SPSTAT_STATE_DRAWING) << 8) & C6273_ESTAT_SPSTAT_MASK);
		}

		// PE。CAUTION: PE_cannot_use（メモリアクセス禁止）は、Memory controllerのコマンドマクロ転送中、
		// PE_texture_buffer_busy（テクスチャバッファのアクセス禁止）は、スプライト動作中とした。
		// PE_idleは、Pixel FIFOが空のときに1（マニュアル：1なら上位3bitのどれかが立つ）。
		// 実機の条件はマニュアルに記述がない 
		u16 pe = 0;
		if (mMemCtrl->isBusy()) {
			pe |= C6273_PESTAT_CANNOT_USE;
		}
		if (mSprite->isBusy()) {
			pe |= C6273_PESTAT_TEXBUF_BUSY;
		}
		if (mPixelFifo->isEmpty()) {
			pe |= (C6273_PESTAT_PIXFIFO_EMPTY | C6273_PESTAT_IDLE);
		}
		estat |= (u16)((pe << 4) & C6273_ESTAT_PESTAT_MASK);

		// TE。CAUTION: TE_cc_prfbsy、TE_prf_frontは、prf（TEの出力バッファ）を持たないため0固定。
		// TE_mc_busyはTEが動作中、TE_s123idleはTEが動作中でないときとした 
		u16 te = 0;
		if (mCmdBus->isTeBusy()) {
			te |= C6273_TESTAT_MC_BUSY;
		}
		else {
			te |= C6273_TESTAT_S123IDLE;
		}
		estat |= (u16)(te & C6273_ESTAT_TESTAT_MASK);
		return (estat);
	}
	// コマンドマクロ実行中は、Command FIFOの空きは常に0 
	if (no == C6273_REG_CFST) {
		if (mReg->getReg(C6273_REG_MSTAT) & C6273_MSTAT_CMBSY) {
			return ((u16)(mReg->getReg(no) & ~C6273_CFST_AFW_MASK));
		}
	}
	return (mReg->getReg(no));
}
//--------------------------------------------------------------------------------------------------
// isMemoryBusy
// Desc		: Texture bufferにアクセス中か（MSTAT: MBSY）。PEの仕事があるか、CMTの転送中、スプライトの動作中 
// Param	: なし 
// Return	: 真=アクセス中 
//--------------------------------------------------------------------------------------------------
bool Core::isMemoryBusy()
{
	return (!mPixelFifo->isEmpty() || mMemCtrl->isBusy() || mSprite->isBusy());
}
//--------------------------------------------------------------------------------------------------
// writeToTBuff
// Desc		: Texture bufferへのCPUダイレクトアクセス（書き込み）。
//			: バンクは、CMT bank selectレジスタ（CMTBK[4..0]）で、アクセスのたびに決まる。
//			: メモリコントローラーを通る。MBSY=1の間も、書き込みは消えない 
// Param	: パックモードか否か 
//			: 領域内のオフセット（パック: 0000〜FFFE、アンパック: 00000〜1FFFE） 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeToTBuff(bool packed, u32 offset, u16 data)
{
	// CAUTION: MBSY=1（PE・CMT・スプライトが使用中）のときの動作は、マニュアルに記述がない。
	// 実機のソフトは、前のスプライトの終わりを待たずに、次のSCTを書いてから、SBSYを待って起動する（市販の本の
	// スプライトのサンプルと、SDKのASLSetSpriteTable）。書き込みが消えると動かないので、受け付ける。
	// 実機は、CPUを待たせていると思われるが、その時間は再現していない。
	// スプライトは、起動の時点でSCTとパターンを読み終えているので、動作中に書き換えても、絵は変わらない 
	u16 bank = mReg->getReg(C6273_REG_CMTBK) & 0x1f;
	mMemCtrl->directWrite(bank, packed, offset, data);
}
//--------------------------------------------------------------------------------------------------
// readFromTBuff
// Desc		: Texture bufferへのCPUダイレクトアクセス（読み出し）。条件はwriteToTBuff()と同じ 
// Param	: パックモードか否か 
//			: 領域内のオフセット 
// Return	: データ。Texture bufferの範囲外は0 
//--------------------------------------------------------------------------------------------------
u16 Core::readFromTBuff(bool packed, u32 offset)
{
	u16 bank = mReg->getReg(C6273_REG_CMTBK) & 0x1f;
	u16 value = 0;
	if (!mMemCtrl->directRead(bank, packed, offset, &value)) {
		value = 0;
	}
	return (value);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// UpdateIrq
// Desc		: 割り込み出力を決め直す。Interrupt status と Interrupt mask から決まる。
//			: 変わったときだけ要求線に伝える。ステータスは、コマンドバス、スプライト、タイミングなどが
//			: 立てるので、Core の入口（クロック、同期、レジスタアクセス、リセット）の最後で呼ぶ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::UpdateIrq()
{
	bool active = isIrqAsserted();
	if (active != mIrqOut) {
		mIrqOut = active;
		if (mIrq) {
			mIrq->setIrq(active);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// CompareRasterHit
// Desc		: Raster hit register（RHC）と、ラスターカウンタを比べる。
//			: 不一致から一致に移ったときに、Raster hit割り込みを発生する 
// Param	: 割り込みを発生してよいか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::CompareRasterHit(bool interrupt)
{
	const bool hit = (mRaster == (s32)mReg->getReg(C6273_REG_RHIT));
	if (hit && !mRasterHit && interrupt) {
		mReg->SET_IRQ(C6273_INT_RHIT);
	}
	mRasterHit = hit;
}
//--------------------------------------------------------------------------------------------------
// ShiftX
// Desc		: 画面の水平のずらしを求める 
// Param	: なし 
// Return	: EHB - VCEの表示開始ドット。正で右へ 
//--------------------------------------------------------------------------------------------------
s32 Core::ShiftX()
{
	// CAUTION: HuC6261のマニュアルには、EHBの推奨値（5MHzで61、7MHzで82〜103）だけがある。
	//        : 左端に付く値を基準にして、そこからの差だけ、画面がずれるとしている 

	return ((s32)TIM_EBLANK(mHtim) - (mUse7MHz ? VCE_LEFT_7MHZ : VCE_LEFT_5MHZ));
}
//--------------------------------------------------------------------------------------------------
// UpdateVblank
// Desc		: 垂直カウンタからVBlankの状態を更新する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::UpdateVblank()
{
	// SVBラスター後にブランク開始、EVBラスター後の表示開始 
	bool vbl = (mRaster < (s32)TIM_EBLANK(mVtim)) || (mRaster >= (s32)TIM_SBLANK(mVtim));

	// Misc Statusレジスタを更新 
	u16 MSTAT = mReg->getReg(C6273_REG_MSTAT);
	bool prev = (MSTAT & C6273_MSTAT_VBL) != 0;
	MSTAT = vbl ? (u16)(MSTAT | C6273_MSTAT_VBL) : (u16)(MSTAT & ~C6273_MSTAT_VBL);
	mReg->setReg(C6273_REG_MSTAT, MSTAT);

	// 垂直ブランク開始 
	if (vbl && !prev) {
		OnVblankStart();
	}
}
//--------------------------------------------------------------------------------------------------
// OnVblankStart
// Desc		: VBlankの開始 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnVblankStart()
{
	// 垂直ブランク割り込み 
	mReg->SET_IRQ(C6273_INT_VBL);

	u16 DPCTL = mReg->getReg(C6273_REG_DPCTL);

	// FSC回のVBlank開始毎に Frame sync 。FSC=0は64回 
	// CAUTION: FSCは書かれた値をそのまま使う（スワップでラッチされるかはマニュアルで不明） 
	if (mVblRemain == 0) {
		u32 fsc = DPCTL & C6273_DPCTL_FSC_MASK;
		mVblRemain = (fsc == 0) ? FSC_ZERO_COUNT : fsc;
	}
	if (--mVblRemain == 0) {
		OnFrameSync();
	}	

	// 手動スワップ（frame control registerのSWP、SWV=1）はVBlankの開始で実行する。
	// 垂直のずらしは、Frame syncと同じ 
	mMemCtrl->onVblankStart(DPCTL, (s32)TIM_EBLANK(mVtim) - C62EMU_VIDEO_TOP_LINE);
}
//--------------------------------------------------------------------------------------------------
// OnHblank
// Desc		: 水平ブランクの開始 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnHblank()
{
	// 手動スワップ（SWV=0）は、メモリコントローラが次のHblankで実行する 
	mMemCtrl->onHblank(
		mReg->getReg(C6273_REG_DPCTL),
		(s32)TIM_EBLANK(mVtim) - C62EMU_VIDEO_TOP_LINE);
}
//--------------------------------------------------------------------------------------------------
// OnFrameSync
// Desc		: Frame sync 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::OnFrameSync()
{
	// frame sync 割り込み 
	mReg->SET_IRQ(C6273_INT_FSY);

	// 固定フレームモードでなければ割り込みだけ 
	u16 DPCTL = mReg->getReg(C6273_REG_DPCTL);
	if ((DPCTL & C6273_DPCTL_ASWP) == 0) {
		return;
	}

	// Auto swap modeのFrame syncで、TE・ラスタライザ・PEはアイドル状態になり、スプライトとコマンドマクロ転送は中断される。
	// アイドル状態から抜けるのは、CPUのSRSTのとき（マニュアル）
	mCmdBus->onFrameSync();
	mSprite->abort();
	mMemCtrl->abortCmt();

	// スワップとクリアはメモリコントローラの仕事。
	// ビデオ出力の垂直のずらしは、EVBがVCEの表示開始ラスターと同じなら0。
	// 水平はずらさない（VCEの取り込み開始＝デバイスの表示開始）
	mMemCtrl->onFrameSync(DPCTL, (s32)TIM_EBLANK(mVtim) - C62EMU_VIDEO_TOP_LINE);
}
//--------------------------------------------------------------------------------------------------
// BlankStart
// Desc		: 水平ブランクの開始位置（HSYNCの立ち下がりからのドット数） 
// Param	: なし 
// Return	: ドット数 
//--------------------------------------------------------------------------------------------------
u32 Core::BlankStart()
{
	return (TIM_SBLANK(mHtim) + TIM_H_I(mMemCtrl->isWideMode()));
}

}	// c6273
}	// c62emu
	
