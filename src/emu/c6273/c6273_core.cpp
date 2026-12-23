//--------------------------------------------------------------------------------------------------
// File		: c6273_core.cpp
// Desc		: AURORA コア 
//--------------------------------------------------------------------------------------------------
#include "c6273_core.h"
#include <stdio.h>
#include <math.h>

// タイミングレジスタのフィールド（HTIMとVTIMは同じ配置）
#define	TIM_SBLANK(r)	(((r) & C6273_HTIM_SHB_MASK) >> 7)	// SHB / SVB
#define	TIM_EBLANK(r)	((r) & C6273_HTIM_EHB_MASK)			// EHB / EVB

// ブランク開始までの追加クロック（マニュアルのi）。
// 256x240モードは6、320x200モード(WDM=1)は7 
#define	TIM_H_I(wide)	((wide) ? 7 : 6)

// FSC=0のときのVBlank数 
#define	FSC_ZERO_COUNT	(64)

// スプライト描画のテスト（1で有効）。TestSpriteInitがSCTを置き、スワップの前にTestSpriteが起動する 
#ifndef C62EMU_TEST_SPRITE
#define C62EMU_TEST_SPRITE 1
#endif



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

	// test: 当時のライブラリの初期化値
	mReg->setReg(C6273_REG_SCTL, C6273_SCTL_HRST);
	writeReg(C6273_REG_ICLR, 0xffff);
	mReg->setReg(C6273_REG_IMSK, 0x0);
	mReg->setReg(C6273_REG_MSTAT, C6273_MSTAT_SEL | C6273_MSTAT_NTRM);
	mReg->setReg(C6273_REG_DPCTL, C6273_DPCTL_BCM1);
	mReg->setReg(C6273_REG_HTIM, 0x9ebd);
	mReg->setReg(C6273_REG_VTIM, 0x8316);
	mReg->setReg(C6273_REG_CMTBK, 0x0);
	mReg->setReg(C6273_REG_SPCLIPL, 0x0000);
	mReg->setReg(C6273_REG_SPCLIPT, 0x0000);
	mReg->setReg(C6273_REG_SPCLIPR, 0x00ff);
	mReg->setReg(C6273_REG_SPCLIPB, 0x00ff);
	mReg->setReg(C6273_REG_RHIT, 0x0);

#if C62EMU_DEBUG
	TestInit();
#endif

	// ステータスとマスクが決まったので、割り込み出力に反映する 
	UpdateIrq();
}
//--------------------------------------------------------------------------------------------------
// onClock
// Desc		: クロック 
// Param	: サイクル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onClock(u32 cycles)
{
	// コマンドマクロの転送（FIFOへ積む）が先。そのあと、時間を渡して、あとはバスに任せる 
	mMemCtrl->onReceiveClock(cycles);
	mMemCtrl->process();
	mSprite->onReceiveClock(cycles);
	mSprite->process();
	mCmdBus->onReceiveClock(cycles);
	mCmdBus->process();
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
	mRasterizer->latchRaster((s32)mRaster - C62EMU_VIDEO_TOP_LINE);
	UpdateIrq();

#if C62EMU_DEBUG
	if (mRaster == (s32)C62EMU_VIDEO_TOP_LINE + 120) {
		const u16 swap[] = {0x9502, 0x0005};	// SWP=1, BSL=10(swap), SWV=0（Hblank）
		SendCommand(swap, 2);
	}
#if C62EMU_TEST_SPRITE
	// スワップの前に、スプライトを起動する（backへ描く）
	if (mRaster == (s32)C62EMU_VIDEO_TOP_LINE + 110) {
		TestSprite();
	}
#endif
#endif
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
	mRasterizer->latchRaster((s32)mRaster - C62EMU_VIDEO_TOP_LINE);

	// 前のフレームで積んだRead pixelの結果が読み戻してあれば、読み出しを促す 
	if (mRasterizer->hasReadBack()) {
		mReg->SET_IRQ(C6273_INT_RBDONE);
	}
	UpdateIrq();

#if C62EMU_DEBUG
	//TestDrawDirect();
	TestDraw();
#endif
}
//--------------------------------------------------------------------------------------------------
// kickVideo
// Desc		: ビデオデータ転送。1画面分の256x240を作る 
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
//			: メモリコントローラーを通る。MBSY=1の間は無視される 
// Param	: パックモードか否か 
//			: 領域内のオフセット（パック: 0000〜FFFE、アンパック: 00000〜1FFFE） 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeToTBuff(bool packed, u32 offset, u16 data)
{
	// CAUTION: マニュアルに記述がない。MBSY=1（PE・CMT・スプライトが使用中）の書き込みは無視する。
	// 同時に走るとデータが壊れるため。待たせる処理は、CPUバスにウェイトを返す口を作るときに決める 
	if (isMemoryBusy()) {
		return;
	}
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

#ifdef C62EMU_DEBUG
void Core::SendCommand(const u16 *words, u32 count)
{
	for (u32 i = 0; i < count; i++) {
		writeReg(C6273_REG_CFIFO, words[i]);
	}
	for (s32 i = 0; i < 64; i++) {
		onClock(1000);
	}
}
// コマンド列を、Texture bufferのバンクbank、バンク内のバイトアドレスaddrに置く。
// 置くのはCPUダイレクトアクセス（パックモード）。バンクは、CMTBKで決まる 
void Core::PlaceMacro(u16 bank, u32 addr, const u16 *words, u32 count)
{
	writeReg(C6273_REG_CMTBK, bank);
	for (u32 i = 0; i < count; i++) {
		writeToTBuff(true, addr + i * 2, words[i]);
	}
}
// 置いてあるコマンド列を、コマンドマクロ（CMT）で実行する。CMTCNTへの書き込みで起動する 
void Core::KickMacro(u16 bank, u32 addr, u32 count)
{
	writeReg(C6273_REG_CMTBK, bank);
	writeReg(C6273_REG_CMTSA, (u16)addr);
	writeReg(C6273_REG_CMTCNT, (u16)(count * 2));
}
// CWT、DTTのテスト（1で有効）。どちらもTestInitのDPCTLを変えるので、片方だけ有効にする。
//   CWT: DPCTLをBCM=10にして、クリアをCWTにする 
//   DTT: DPCTLをBCM=01、DTT=1にして、前のフレームの絵をバンク4へコピーし、四角形のテクスチャに使う 
#ifndef C62EMU_TEST_CWT
#define C62EMU_TEST_CWT 0
#endif
#ifndef C62EMU_TEST_DTT
#define C62EMU_TEST_DTT 1
#endif
// ラインのテスト（1で有効）。画面の下半分に、Poly line、Line listを描く（BuildTestLines）
#ifndef C62EMU_TEST_LINE
#define C62EMU_TEST_LINE 1
#endif
// Overlay LUTのテスト（1で有効）。オーバーレイ面（Display buffer[15..14]）に1、2、3を書いた四角形を描く
// （BuildTestOverlay）。PE control registerのOLENを立て、PE maskでオーバーレイ面を保護する（TestInit）
#ifndef C62EMU_TEST_OVERLAY
#define C62EMU_TEST_OVERLAY 1
#endif
// テストのPE control registerに足すビット。OLENは、swapのあとで有効になるので、どのコマンド列にも足しておく 
static const u16 TEST_PE_OLEN = C62EMU_TEST_OVERLAY ? C6273_PE_CR_OLEN : 0;
void Core::TestInit()
{
	// 表示制御。自動スワップ、BCM=01、FSC=1 
	//mReg->setReg(C6273_REG_DPCTL, C6273_DPCTL_BCM1 | C6273_DPCTL_ASWP | 1);
	//mReg->setReg(C6273_REG_DPCTL, C6273_DPCTL_BCM1 | 1);
	mReg->setReg(C6273_REG_DPCTL, C6273_DPCTL_HCE | 1);   // BCM=0、HCE=1

	// タイミングのラッチをやり直す 
	mHtim = mReg->getReg(C6273_REG_HTIM);
	mVtim = mReg->getReg(C6273_REG_VTIM);

	// ウィンドウスケーリング [scx, trx, scy, try]（256x256の中心、縦横比1対1）
	const u16 scale[] = {0x8805, 128, 128, (u16)-128, 128};
	SendCommand(scale, 5);

	// ウィンドウクリップ [left, top, right, bottom]
	const u16 clip[] = {0x8705, 0, 0, 255, 255};
	SendCommand(clip, 5);

#if 0
	// TEコントロール。BCE、RJMとも0 
	const u16 te_control[] = {0x8602, C6273_TE_CR_ICM};
	SendCommand(te_control, 2);
#else
	// TEコントロール。I-Cカラーモード、ライト有効 
	//const u16 te_control[] = {0x8602, C6273_TE_CR_ICM | C6273_TE_CR_LTEN};
	//const u16 te_control[] = {0x8602, C6273_TE_CR_ICM | C6273_TE_CR_LTEN | C6273_TE_CR_SPEN};
	const u16 te_control[] = {
		0x8602,
		C6273_TE_CR_ICM | C6273_TE_CR_LTEN | C6273_TE_CR_SPEN | C6273_TE_CR_MSH | C6273_TE_CR_NNF
		//C6273_TE_CR_ICM | C6273_TE_CR_LTEN | C6273_TE_CR_SPEN | C6273_TE_CR_MSH
		//C6273_TE_CR_ICM | C6273_TE_CR_LTEN | C6273_TE_CR_SPEN | C6273_TE_CR_MSH | C6273_TE_CR_NNF | C6273_TE_CR_RJM
	};
	SendCommand(te_control, 2);
#endif

	// ノーマルマトリクス（単位行列）
	const u16 nmtx[] = {0x810a, 0x7fff,0,0, 0,0x7fff,0, 0,0,0x7fff};
	SendCommand(nmtx, 10);

	// ライト1。-Z（奥）へ進む光。ライト2は使わない
	const u16 light1[] = {0x8204, 0, 0, 0x8000};
	SendCommand(light1, 4);

	// ライト係数。ambient, diffuse1, diffuse2, specular1, specular2
	//const u16 coef[] = {0x8406, 0x1000, 0x6000, 0, 0, 0};
	const u16 coef[] = {0x8406, 0x1000, 0x4000, 0, 0x3000, 0};
	SendCommand(coef, 6);

	// すべて描く
	const u16 mesh[] = {0x8902, 0xa5a5};
	SendCommand(mesh, 2);	

	// PEコントロール 
	const u16 pe_control[] = {0x9302, TEST_PE_OLEN};
	//const u16 pe_control[] = {0x9302, C6273_PE_CR_FLSHI};
	//const u16 pe_control[] = {0x9302, C6273_PE_CR_FLSHC};
	SendCommand(pe_control, 2);
	
	// PE flash IC regisger
	const u16 pe_flashic[] = {0x9802, 0x01c0};
	SendCommand(pe_flashic, 2);

	// PEクリアカラー 
	const u16 clearColor[] = {0x9602, 0x0802};
	SendCommand(clearColor, 2);

	// PE IC mask
	const u16 icMask[] = {0x9702, 0x0fc7};
	SendCommand(icMask, 2);

#if C62EMU_TEST_OVERLAY
	// Overlay LUT。LUT[1..3]は、パレットのインデックス（下位9bit）。0〜15は灰色、16以降は色 
	const u16 lut1[] = {0xe102, 0x0011};
	const u16 lut2[] = {0xe202, 0x0015};
	const u16 lut3[] = {0xe302, 0x000f};
	SendCommand(lut1, 2);
	SendCommand(lut2, 2);
	SendCommand(lut3, 2);

	// PE mask。3Dなどの描画で、オーバーレイ面（bit15:14）を書き換えないようにする。
	// オーバーレイ面は、BuildTestOverlayが、一時的にマスクを変えて書く 
	const u16 peMask[] = {0x9202, 0x3fff};
	SendCommand(peMask, 2);
#endif

	// オブジェクト行列。1.8.7の単位行列 
	u16 mtx[1 + 16] = {0x8011};
	for (s32 i = 0; i < 4; i++) {
		mtx[1 + i * 4 + i] = 0x0080;
	}
	SendCommand(mtx, 17);

	// TestDrawのコマンド列を、Texture bufferに置く。三角形の向きが違う2本（a=±16384）。
	// 毎フレーム、どちらかをCMTで起動するだけにする 
	for (u32 k = 0; k < 2; k++) {
		const u16 a = (k == 0) ? (u16)-16384 : (u16)16384;
		const u16 list[] = {
			// PE control 
			0x9302, TEST_PE_OLEN,
			// Triangle list（法線つき。ライトで I が変わる）。[c,x,y,z,nx,ny,nz] x3
			0x2116,
			0x0fc1, 0,            (u16)a,  0,  0x0000, 0x0000, 0x7fff,	// 正面向き
			0x0fc1, (u16)-16384, (u16)-a, 0,  0x5a82, 0x0000, 0x5a82,	// 45度
			0x0fc1, 16384,       (u16)-a, 0,  0x7fff, 0x0000, 0x0000,	// 横向き
			// PE control（シャドウ）
			0x9302, C6273_PE_CR_SDW | TEST_PE_OLEN,
			0x200d,
			0x0001, 0,           (u16)4096,  0,
			0x0001, (u16)-4096,  (u16)-4096, 0,
			0x0001, 4096,        (u16)-4096, 0,
		};
		PlaceMacro(TEST_MACRO_BANK, k * TEST_MACRO_STRIDE, list, sizeof(list) / sizeof(list[0]));
		mTestMacroWords = sizeof(list) / sizeof(list[0]);
	}

#if 1
	// テクスチャのテスト。上のコマンド列を、テクスチャ付きの四角形に置き換える 
	TestTextureInit();
#endif

#if C62EMU_TEST_CWT
	// CWT（Clear with Texture）のテスト。バックバッファを、テクスチャバンク2のコピーでクリアする。
	// バンク2は、左上の16x16だけにチェッカーがある（残りは0）。
	// 期待する絵：クリア（背景）の左上に、チェッカーが(-XOFST, -YOFST)ずれて出る。
	// 例）XOFST=8, YOFST=8なら、チェッカーの右下の4分の1（8x8）だけが、画面の左上に見える。
	// 値を変えて、スクロールやラップ（XWE）、クリアカラー埋め（YWE=0）を見る。
	mReg->setReg(C6273_REG_DPCTL, C6273_DPCTL_BCM2 | 1);

	// PE clear texture select。ISFT=00、TXTSEL=2
	const u16 cwtTex[] = {0x9902, 0x0002};
	SendCommand(cwtTex, 2);

	// PE CWT X offset。XWE=1（ラップ）、XBS=01（1バンク）、XOFST=8 
	const u16 cwtX[] = {0x9b02, (u16)(0x8000 | (1 << 13) | 8)};
	SendCommand(cwtX, 2);

	// PE CWT Y offset。YWE=0（クリアカラーで埋める）、YBS=1（1バンク）、YOFST=8 
	const u16 cwtY[] = {0x9c02, (u16)((1 << 13) | 8)};
	SendCommand(cwtY, 2);
#endif

#if C62EMU_TEST_DTT
	// DTT（Display to Texture copy）のテスト。スワップのたびに、新しくbackになった面（前のフレームの絵）を
	// バンク4へコピーする。四角形は、バンク4の全体（256x256）をテクスチャにする（TestTextureInit）。
	// 期待する絵：四角形の中に、前のフレームの絵（背景と四角形）が縮小されて写り、
	// フレームごとに入れ子（トンネル）になる。
	// DTTの画素は、バンクグループ1x1、オフセット0で、表示の(X, Y)がバンク4の(X, Y)へ入る。
	// 表示は256x240なので、バンク4の下の16行は、書かれない（0のまま）。
	mReg->setReg(C6273_REG_DPCTL, C6273_DPCTL_BCM1 | C6273_DPCTL_DTT | 1);
	const u16 dttTex[] = {0x9902, 0x0004};
	SendCommand(dttTex, 2);
	const u16 dttX[] = {0x9b02, (u16)(1 << 13)};
	SendCommand(dttX, 2);
	const u16 dttY[] = {0x9c02, (u16)(1 << 13)};
	SendCommand(dttY, 2);
#endif

#if C62EMU_TEST_SPRITE
	TestSpriteInit();
#endif
}
// ラインのテスト用のコマンド列を作る（TestTextureInitが、三角形のコマンド列のあとにつなぐ）。
// 座標はディスプレイ座標（256x256のウィンドウスケーリング。1画素 = 256）。Zは0（手前。Z bufferは65535）。
// 期待する絵（256x240の表示。座標はディスプレイ座標）：
//   A (36,192)中心、半径26  Poly line option 0（頂点カラー）。五芒星。頂点ごとにIが違い（6→63）、
//        線の色が、頂点から頂点へなめらかに変わる。色のCは、各線分の終点の値（C=2,3,4,5,6,1）
//   B (74..148,172..236)    Line list option 8（default color）。水平、垂直、45度、緩い傾き、急な傾きの5本。
//        どれも幅1画素。端点が含まれる（線の両端が欠けない）
//   C (160..250,160..180)   Zの補間。水平線P（Z=-0.5。奥から2分の1）を先に描き、そのあと、斜めの線Q1、Q2を描く。
//        Q1は上端が奥、下端が手前。Pと交わる点で手前なので、Pの色を上書きする（途切れない）。
//        Q2は上端が手前、下端が奥。Pと交わる点で奥なので、Pが残り、Q2に1画素の欠けができる
//   D (160..250,192..232)   背面カリング（BCE=1、NNF=0、ライト有効）。上から順に、
//        192 front/front（描く）、200 back/back（捨てる。線が出ない）、208 front/back（描く。Iが線に沿って変わる）、
//        216 面法線back（Line listのoption a。捨てる。線が出ない）、224 面法線front（描く）、
//        232 法線なし（頂点カラー。描く。カリングしない）
//   E (8..62,230..238)      Poly line option 2（面カラー、面法線）。ジグザグ。線分ごとに色が違う（C=2,4,6）
// 戻り値は、書いたワード数 
u32 Core::BuildTestLines(u16 *out, u32 capacity)
{
	u32 w = 0;
	u32 header = 0;
	auto X = [](s32 px) { return (u16)(s16)((px - 128) * 256); };
	auto Y = [](s32 py) { return (u16)(s16)((128 - py) * 256); };
	auto IC = [](u32 i, u32 c) { return (u16)((i << 6) | c); };
	const u16 Z0 = 0;
	const u16 Z_HALF = (u16)(s16)-16384;
	const u16 Z_FAR = (u16)(s16)-32768;
	const u16 FRONT[3] = { 0x0000, 0x0000, 0x7fff };
	const u16 BACK[3] = { 0x0000, 0x0000, (u16)-0x7fff };
	auto begin = [&](u32 op, u32 option) { header = w++; out[header] = (u16)((op << 12) | (option << 8)); };
	auto end = [&]() { out[header] |= (u16)(w - header); };
	auto vert = [&](s32 px, s32 py, u16 z) { out[w++] = X(px); out[w++] = Y(py); out[w++] = z; };
	auto normal = [&](const u16 *n) { out[w++] = n[0]; out[w++] = n[1]; out[w++] = n[2]; };

	// このあとのBCEの確認のために、TE controlを変える。終わったら、TestInitの値に戻す 
	const u16 CR_BASE = C6273_TE_CR_ICM | C6273_TE_CR_LTEN | C6273_TE_CR_SPEN | C6273_TE_CR_MSH | C6273_TE_CR_NNF;
	const u16 CR_BCE = C6273_TE_CR_ICM | C6273_TE_CR_LTEN | C6273_TE_CR_SPEN | C6273_TE_CR_MSH | C6273_TE_CR_BCE;

	// ライトを使わないIの確認のために、まずNNFもBCEも使わず、ライトなしにする 
	out[w++] = 0x8602;
	out[w++] = C6273_TE_CR_ICM | C6273_TE_CR_MSH;

	// A: 五芒星 
	{
		begin(0x3, 0x0);
		const u32 order[6] = { 0, 2, 4, 1, 3, 0 };
		const u32 inten[6] = { 6, 18, 30, 42, 54, 63 };
		const u32 col[6] = { 1, 2, 3, 4, 5, 6 };
		for (u32 i = 0; i < 6; i++) {
			const double a = (-90.0 + 72.0 * order[i]) * 3.14159265358979 / 180.0;
			out[w++] = IC(inten[i], col[i]);
			vert(36 + (s32)lround(26.0 * cos(a)), 192 + (s32)lround(26.0 * sin(a)), Z0);
		}
		end();
	}

	// B: Line list option 8。TE default color registerの色（TestTextureInitが0x0fc1にしている）
	{
		begin(0x4, 0x8);
		vert(74, 172, Z0);  vert(134, 172, Z0);		// 水平 
		vert(80, 178, Z0);  vert(80, 236, Z0);		// 垂直 
		vert(88, 180, Z0);  vert(128, 220, Z0);		// 45度 
		vert(88, 232, Z0);  vert(138, 216, Z0);		// 緩い傾き（傾き0.32）
		vert(140, 178, Z0); vert(148, 236, Z0);		// 急な傾き 
		end();
	}

	// C: Zの補間。P（水平、Z=-0.5）、Q1（奥→手前）、Q2（手前→奥）
	{
		begin(0x4, 0x8);
		vert(160, 172, Z_HALF); vert(250, 172, Z_HALF);
		end();
		begin(0x4, 0x0);
		out[w++] = IC(63, 2); vert(180, 160, Z_FAR);
		out[w++] = IC(63, 2); vert(200, 180, Z0);
		out[w++] = IC(63, 3); vert(215, 160, Z0);
		out[w++] = IC(63, 3); vert(235, 180, Z_FAR);
		end();
	}

	// D: 背面カリング。BCE=1、NNF=0、ライト有効 
	out[w++] = 0x8602;
	out[w++] = CR_BCE;
	{
		begin(0x4, 0x9);							// 頂点法線。default color 
		vert(160, 192, Z0); normal(FRONT); vert(250, 192, Z0); normal(FRONT);	// 192: front/front 
		vert(160, 200, Z0); normal(BACK);  vert(250, 200, Z0); normal(BACK);		// 200: back/back（捨てる）
		vert(160, 208, Z0); normal(FRONT); vert(250, 208, Z0); normal(BACK);		// 208: front/back 
		end();
		begin(0x4, 0xa);							// 面法線。default color 
		vert(160, 216, Z0); vert(250, 216, Z0); normal(BACK);						// 216: back（捨てる）
		vert(160, 224, Z0); vert(250, 224, Z0); normal(FRONT);					// 224: front 
		end();
		begin(0x4, 0x0);							// 法線なし 
		out[w++] = IC(63, 1); vert(160, 232, Z0);
		out[w++] = IC(20, 5); vert(250, 232, Z0);									// 232: 色が変わる 
		end();
	}

	// E: Poly line option 2。[x,y,z]、[c,x,y,z,fn] x3。面法線は正面向き 
	out[w++] = 0x8602;
	out[w++] = CR_BASE;
	{
		begin(0x3, 0x2);
		vert(8, 236, Z0);
		out[w++] = IC(63, 2); vert(26, 230, Z0); normal(FRONT);
		out[w++] = IC(63, 4); vert(44, 236, Z0); normal(FRONT);
		out[w++] = IC(63, 6); vert(62, 230, Z0); normal(FRONT);
		end();
	}
	(void)capacity;
	return (w);
}
// Overlay LUTのテスト用のコマンド列を作る（TestTextureInitが、ラインのコマンド列のあとにつなぐ）。
// 期待する絵（256x240の表示。座標はディスプレイ座標）：
//   (200,110)、(220,110)、(240,110)  16x16の四角形。オーバーレイ面の値が、左から1、2、3。
//        TestInitのLUT（LUT[1]=0x011、LUT[2]=0x015、LUT[3]=0x00f）のパレットの色で表示される。
//        四角形の外は、オーバーレイ面が0（透明）で、ディスプレイ面が見える 
// 戻り値は、書いたワード数 
u32 Core::BuildTestOverlay(u16 *out, u32 capacity)
{
	u32 w = 0;
	if (capacity < 32) {
		return (0);
	}

	// PE mask。オーバーレイ面（bit15:14）とPVLD[0]（bit12）だけを書く。Hidden clearで消されないように、
	// PVLD[0]も立てる 
	out[w++] = 0x9202;
	out[w++] = 0xd000;
	for (u32 i = 0; i < 3; i++) {
		// Fill buffer。[left, top, right, bottom, D, Z]。Dは、オーバーレイ面の値 | PVLD[0] 
		const u16 x = (u16)(200 + i * 20);
		out[w++] = 0xa007;
		out[w++] = x;
		out[w++] = 110;
		out[w++] = (u16)(x + 15);
		out[w++] = 125;
		out[w++] = (u16)(((i + 1) << 14) | 0x1000);
		out[w++] = 0xffff;
	}
	out[w++] = 0x9202;
	out[w++] = 0x3fff;
	return (w);
}
// スプライトのテスト。パターンは、TestTextureInitがバンク2の左上に置いた16x16のチェッカー
// （4x4のブロック。(1,1)と(2,2)のブロックは透明）。SCTは、バンクTEST_SPRITE_BANKの先頭から置く。
// 期待する絵（256x240の表示。座標はディスプレイ座標）：
//   (8,8)〜  Fnc 1 の反転。パターンの左半分（8x16）を、16画素おきに4個。
//            左から、通常、左右反転、上下反転、両方反転（透明ブロックの位置がすべて違う）
//   (8,40)  Fnc 3 2倍拡大（32x32）。左と上のテクセルが半分欠ける（+0.5の開始位置のため）
//   (80,40) Fnc 3 回転30度（32x32の表示）。パターンの外は透明 
//   (130,8) Fnc 4 波（行ごとにXOffがずれる）
//   (180,60) Fnc 1。Sprite windowの右端（188）で切れて、右半分が消える 
//   (160,8) Fnc 1。Flag set=0100（衝突判定面のbit14）。CDenなし 
//   (168,8) Fnc 1。CDen、CDres.idx=2、Flag check=0100。上のスプライトと重なる。
//            3D（0xd000を書く）の上は、bit14が立つので、判定が全面で当たる。3Dのない上の端に置いた。
//            結果は、CD result register 0のCDRST2（bit11:8）が0100になる（0x0400）。
//            次の起動の前に、前の結果を、printfで出す（最初の5回）
//   Sprite windowは(4,4)〜(188,100)。(8,8)の左上は、窓の内側 
void Core::TestSpriteInit()
{
	static const u32 SCT_COUNT = TEST_SPRITE_COUNT;
	u16 sct[SCT_COUNT][16] = {};
	const u16 TEX = 2;			// パターンのバンク 
	const u16 FLAGS = 0x0030;	// Flag set=0011（PVLDを立てる）
	u32 n = 0;

	// Fnc 1 の反転。パターンの左半分（8x16。2ブロック幅）を使う。
	// 16x16全体は、左右反転と上下反転が同じ絵になるので、見分けられない。
	// 左半分なら、透明ブロックの位置が、通常(1,1)、左右反転(0,1)、上下反転(1,2)、両方(0,2)と、すべて違う 
	const u16 flipFlags[4] = {0, (u16)(1 << 8), (u16)(1 << 9), (u16)((1 << 8) | (1 << 9))};
	for (u32 i = 0; i < 4; i++) {
		sct[n][0] = (u16)((1 << 13) | flipFlags[i] | TEX);
		sct[n][1] = FLAGS;
		sct[n][2] = (u16)(8 + i * 16);
		sct[n][3] = 8;
		sct[n][4] = (u16)(7 | (15 << 8));
		sct[n][5] = 0;
		n++;
	}

	// Fnc 3 2倍拡大。スキャン幅 0.5 
	sct[n][0] = (u16)((3 << 13) | TEX);
	sct[n][1] = FLAGS;
	sct[n][2] = 8;
	sct[n][3] = 40;
	sct[n][4] = (u16)(31 | (31 << 8));
	sct[n][5] = 0;
	sct[n][7] = (u16)(15 | (15 << 8));
	sct[n][8] = 0;
	sct[n][9] = 0;
	sct[n][10] = 128;
	sct[n][11] = 0;
	n++;

	// Fnc 3 回転30度。表示の中心が、パターンの中心（8,8）に来るように基準点を決める 
	{
		const double rad = 30.0 * 3.14159265358979 / 180.0;
		const double cs = cos(rad);
		const double sn = sin(rad);
		const double off = 8.0 - 0.5;
		sct[n][0] = (u16)((3 << 13) | TEX);
		sct[n][1] = FLAGS;
		sct[n][2] = 80;
		sct[n][3] = 40;
		sct[n][4] = (u16)(31 | (31 << 8));
		sct[n][5] = 0;
		sct[n][7] = (u16)(15 | (15 << 8));
		sct[n][8] = (u16)(s16)floor(off - 15.5 * (cs - sn) + 0.5);
		sct[n][9] = (u16)(s16)floor(off - 15.5 * (cs + sn) + 0.5);
		sct[n][10] = (u16)(s16)floor(cs * 256.0 + 0.5);
		sct[n][11] = (u16)(s16)floor(sn * 256.0 + 0.5);
		n++;
	}

	// Fnc 4 波。パラメータテーブルは、同じバンクの0x1000（16byte境界） 
	sct[n][0] = (u16)((4 << 13) | TEX);
	sct[n][1] = FLAGS;
	sct[n][2] = 130;
	sct[n][3] = 8;
	sct[n][4] = (u16)(15 | (15 << 8));
	sct[n][5] = 0;
	sct[n][7] = (u16)(15 | (15 << 8));
	sct[n][12] = TEST_SPRITE_BANK;
	sct[n][13] = 0x1000;
	n++;

	// Fnc 1。Sprite windowの右端で切れる 
	sct[n][0] = (u16)((1 << 13) | TEX);
	sct[n][1] = FLAGS;
	sct[n][2] = 180;
	sct[n][3] = 60;
	sct[n][4] = (u16)(15 | (15 << 8));
	n++;

	// 衝突判定。先に描くスプライトが、衝突判定面のbit14に書き、後のスプライトが、重なりを判定する 
	sct[n][0] = (u16)((1 << 13) | TEX);
	sct[n][1] = (u16)(FLAGS | (0x4 << 4));
	sct[n][2] = 160;
	sct[n][3] = 8;
	sct[n][4] = (u16)(15 | (15 << 8));
	n++;
	sct[n][0] = (u16)((1 << 13) | TEX);
	sct[n][1] = (u16)(0x8000 | (2 << 8) | FLAGS | 0x4);	// CDen、CDres.idx=2、Flag check=0100 
	sct[n][2] = 168;
	sct[n][3] = 8;
	sct[n][4] = (u16)(15 | (15 << 8));
	n++;

	for (u32 i = 0; i < SCT_COUNT; i++) {
		PlaceMacro(TEST_SPRITE_BANK, i * 32, sct[i], 16);
	}

	// Fnc 4のパラメータテーブル。1行4ワード（XOff, YOff, XScan, YScan）
	for (u32 r = 0; r < 16; r++) {
		const u16 row[4] = {(u16)(s16)floor(4.0 * sin(r * 0.8) + 0.5), 0, 256, 0};
		PlaceMacro(TEST_SPRITE_BANK, 0x1000 + r * 8, row, 4);
	}
}
void Core::TestSprite()
{
	// 前の起動の衝突判定の結果を、出してからクリアする 
	static u32 sCdLog = 0;
	if (sCdLog < 5) {
		printf("TestSprite: CD result = %04x %04x\n",
			mReg->getReg(C6273_REG_CDRS0), mReg->getReg(C6273_REG_CDRS1));
		sCdLog++;
	}
	writeReg(C6273_REG_CDRS0, 0);
	writeReg(C6273_REG_CDRS1, 0);

	// Sprite window clip 
	writeReg(C6273_REG_SPCLIPL, 4);
	writeReg(C6273_REG_SPCLIPT, 4);
	writeReg(C6273_REG_SPCLIPR, 188);
	writeReg(C6273_REG_SPCLIPB, 100);

	// SCT address Hi（SBNK=3、SCTNO[10..8]=0、SCTWDC[10..8]=0）、Sprite control（SCTNO[7..0]=0、SCTWDC[7..0]=7）。
	// 書き込みで起動する 
	writeReg(C6273_REG_SCTAH, (u16)(TEST_SPRITE_BANK << 3));
	writeReg(C6273_REG_SPCTL, (u16)TEST_SPRITE_COUNT);
}
void Core::TestDraw()
{
	// 置いてあるコマンド列を起動する。前のCMTが残っていれば、ペンディングになる 
	static u32 sFlip = 0;
	sFlip ^= 1;
	KickMacro(TEST_MACRO_BANK, sFlip * TEST_MACRO_STRIDE, mTestMacroWords);

	// PESYNCが立っていたら、ログに出して下ろす（確認用。最初の数回だけ）
	static u32 sPesyncLog = 0;
	u16 istat = mReg->getReg(C6273_REG_ISTAT);
	if ((istat & C6273_INT_PESYNC) && (sPesyncLog < 5)) {
		printf("TestDraw: PESYNC (%u)\n", sPesyncLog);
		sPesyncLog++;
	}
	mReg->setReg(C6273_REG_ISTAT, (u16)(istat & ~C6273_INT_PESYNC));
}
// 以前のTestDraw（コマンドを毎フレームFIFOへ直接書く。各種の形の三角形を試す）
void Core::TestDrawDirect()
{
	// TEフレームコントロール 
	//const u16 frameControl[] = {0x9502, 0x000d};
	//const u16 frameControl[] = {0x9502, 0x0009};
	//const u16 frameControl[] = {0x9502, 0x000b};
	//const u16 frameControl[] = {0x9502, 0x000f};
	//SendCommand(frameControl, 2);

	// Triangle list。[c,x,y,z] x3。色は12bitの白（I=8, C=1）
#if 1

	static u32 sFlip = 0;
	sFlip ^= 1;
	s16 a = sFlip ? 16384 : -16384;

	const u16 pe_control[] = {0x9302, 0};
	//const u16 pe_control[] = {0x9302, C6273_PE_CR_FOG | C6273_PE_CR_DZD};   // 0x0048
	SendCommand(pe_control, 2);
#if 0
#if 0
	const u16 tri[] = {
		0x200d,
		0x0001, 0,            (u16)a,  0,
		0x0801, (u16)-16384, (u16)-a, 0,
		0x0fc1, 16384,       (u16)-a, 0,
	};
#else
	const u16 tri[] = {
		0x200d,
		0x0001, 0,            (u16)a,  0,        // 手前（z=0）
		0x0001, (u16)-16384, (u16)-a, (u16)-16000, // 中間
		0x0001, 16384,       (u16)-a, (u16)-32000, // 奥
	};
#endif
	SendCommand(tri, 13);
#else

#if 1

#if 0
	const u16 tri[] = {
		0x2116,
		0x0fc1, 0,            (u16)a,  0,  0x0000, 0x0000, 0x7fff,	// 正面向き
		0x0fc1, (u16)-16384, (u16)-a, 0,  0x5a82, 0x0000, 0x5a82,	// 45度
		0x0fc1, 16384,       (u16)-a, 0,  0x7fff, 0x0000, 0x0000,	// 横向き
	};

#else // 法線反転 

#if 1
	const u16 tri[] = {
		0x2116,
		0x0fc1, 0,            (u16)a,  0,  0x0000, 0x0000, (u16)-0x7fff,	// 正面の裏
		0x0fc1, (u16)-16384, (u16)-a, 0,  (u16)-0x5a82, 0x0000, (u16)-0x5a82,	// 135度（裏）
		0x0fc1, 16384,       (u16)-a, 0,  0x7fff, 0x0000, 0x0000,	// 横向き（Z=0）
	};
#else	// 線
	const u16 tri[] = {
		0x2116,
		0x0fc1, 0,            (u16)a,  0,  0x0000, 0x0000, (u16)-0x7fff,	// 正面の裏
		0x0fc1, 0,            (u16)a,  0,  0x0000, 0x0000, (u16)-0x7fff,	// 正面の裏
		0x0fc1, 16384,       (u16)-a, 0,  0x7fff, 0x0000, 0x0000,	// 横向き（Z=0）
	};
#endif
#endif
	SendCommand(tri, 22);	
#else
	const u16 tri[] = {
		0x220e,
		0,            (u16)a,  0,		// vertex 1
		(u16)-16384, (u16)-a, 0,		// vertex 2
		0x0fc1,					// 面の色
		16384,       (u16)-a, 0,		// vertex 3
		0x0000, 0x0000, 0x7fff,			// 面法線
	};
	SendCommand(tri, 14);
#endif
#endif

#else
	const u16 tri[] = {
		0x200d,
		0x0801, 0,       16384,  0,
		0x0801, (u16)-16384, (u16)-16384, 0,
		0x0801, 16384,   (u16)-16384, 0,
	};
	SendCommand(tri, 13);
#endif


	const u16 pe_control_shadow[] = {0x9302, C6273_PE_CR_SDW};
	SendCommand(pe_control_shadow, 2);

	const u16 shadow[] = {
		0x200d,
		0x0001, 0,           (u16)4096,  0,
		0x0001, (u16)-4096,  (u16)-4096, 0,
		0x0001, 4096,        (u16)-4096, 0,
	};
	SendCommand(shadow, 13);

}
void Core::TestTextureInit()
{
	// 透視。真なら、オブジェクト行列の4行目で、W = 0.875 + 0.25 * y にする（1.8.7）。
	// 上辺（y=+0.5）はW=1.0、下辺（y=-0.5）はW=0.75。下辺が手前になり、台形で下が広がる 
#if C62EMU_TEST_DTT
	const bool perspective = false;
#else
	const bool perspective = true;
#endif
	{
		u16 mtx[1 + 16] = {0x8011};
		for (s32 i = 0; i < 4; i++) {
			mtx[1 + i * 4 + i] = 0x0080;
		}
		if (perspective) {
			mtx[1 + 3 * 4 + 1] = 0x0020;	// M31 = 0.25
			mtx[1 + 3 * 4 + 3] = 0x0070;	// M33 = 0.875
		}
		SendCommand(mtx, 17);
	}

	// TE uv offset register（初期値は不定）と、TE default color register（I最大、C=1）
	const u16 uvOffset[] = {0x8c03, 0, 0};
	SendCommand(uvOffset, 3);
	const u16 defColor[] = {0x8d02, 0x0fc1};
	SendCommand(defColor, 2);

	// イメージを置くコマンド列（Put imageはFIFOより長いので、CMTで送る）。
	// 4x4のチェッカー。(1,1)と(2,2)のブロックは透明（0）。
	// 1つのPut imageは250画素以下なので、16x8を2つ 
#if C62EMU_TEST_DTT
	static const u32 TEX_BANK = 2;		// イメージを置くバンク 
	static const u32 QUAD_BANK = 4;		// 四角形のテクスチャ（DTTのコピー先）
#else
	static const u32 TEX_BANK = 2;
	static const u32 QUAD_BANK = 2;
#endif
	static const u32 TEX_PUT_ADDR = 0x200;
	u16 image[2 + 2 * (5 + 128) + 1];
	u32 n = 0;
	image[n++] = 0x9002;
	image[n++] = (u16)TEX_BANK;
	for (u32 half = 0; half < 2; half++) {
		image[n++] = (u16)(0x6100 | (4 + 128 + 1));
		image[n++] = 0;
		image[n++] = (u16)(half * 8);
		image[n++] = 15;
		image[n++] = (u16)(half * 8 + 7);
		for (u32 y = half * 8; y < half * 8 + 8; y++) {
			for (u32 x = 0; x < 16; x++) {
				const u32 bx = x / 4;
				const u32 by = y / 4;
				u16 c = ((bx ^ by) & 1) ? 0x0e01 : 0x0801;
				if (((bx == 1) && (by == 1)) || ((bx == 2) && (by == 2))) {
					c = 0;
				}
				image[n++] = c;
			}
		}
	}
	PlaceMacro(TEST_MACRO_BANK, TEX_PUT_ADDR, image, n);
	KickMacro(TEST_MACRO_BANK, TEX_PUT_ADDR, n);
	for (s32 i = 0; i < 1024; i++) {
		onClock(1000);
	}

	// 四角形（三角形2つ）。TestDrawが、2つのコマンド列を交互に起動する 
	const s16 s = 16384;
	const s16 px[4] = { -s, s, s, -s };
	const s16 py[4] = { s, s, -s, -s };
#if C62EMU_TEST_DTT
	const u16 pu[4] = { 0, 255, 255, 0 };
	const u16 pv[4] = { 0, 0, 255, 255 };
	const u16 su[4] = { 0, 15, 15, 0 };		// 種の四角形（バンク2のチェッカー）
	const u16 sv[4] = { 0, 0, 15, 15 };
#else
	const u16 pu[4] = { 0, 15, 15, 0 };
	const u16 pv[4] = { 0, 0, 15, 15 };
#endif
	const u16 nrm[4][3] = {
		{ 0x0000, 0x0000, 0x7fff },
		{ 0x5a82, 0x0000, 0x5a82 },
		{ 0x7fff, 0x0000, 0x0000 },
		{ 0x0000, 0x0000, 0x7fff },
	};
#if 0
	const u32 tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
	u16 words[2][TEST_MACRO_WORDS_MAX];
	u32 count[2];
	for (u32 k = 0; k < 2; k++) {
		const u32 kind = 2;
		u32 w = 0;
		words[k][w++] = 0x9002;						// texture select

		words[k][w++] = (u16)TEX_BANK;
		words[k][w++] = 0x9302;						// PE control
		words[k][w++] = TEST_PE_OLEN | ((kind == 0) ? 0
					  : (kind == 1) ? C6273_PE_CR_TLEN
					  : (C6273_PE_CR_TLEN | C6273_PE_CR_TLM));
		words[k][w++] = (kind == 0) ? 0x241f : 0x2531;	// 三角形リスト option4 / option5
		for (u32 t = 0; t < 2; t++) {
			for (u32 j = 0; j < 3; j++) {
				const u32 i = tri[t][j];
				words[k][w++] = pu[i];
				words[k][w++] = pv[i];
				words[k][w++] = (u16)px[i];
				words[k][w++] = (u16)py[i];
				words[k][w++] = 0;
				if (kind != 0) {
					words[k][w++] = nrm[i][0];
					words[k][w++] = nrm[i][1];
					words[k][w++] = nrm[i][2];
				}
			}
		}
		count[k] = w;
	}
#else
	const u32 tri[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
	const u32 stripOrder[4] = { 0, 1, 3, 2 };		// ストリップの頂点の順（三角形 0,1,3 と 1,3,2）
	const u16 fnor[3] = { 0x5a82, 0x0000, 0x5a82 };	// 面法線

#if 1
	// テクスチャ付き
	//   0=ライト無し(option4)、1=TLEN(option5)、2=TLEN+TLM(option5)、3=TLEN(option6。面法線)
	// default color（テクスチャなし。TE default color registerの色）
	//   4=法線なし(option8)、5=頂点法線(option9)、6=面法線(optionA)
	// strip: 真=三角形ストリップ、偽=三角形リスト
#if C62EMU_TEST_DTT
	const u32 kind = 0;
#else
	const u32 kind = 6;
#endif
	const bool strip = true;

	u16 words[2][TEST_MACRO_WORDS_MAX];
	u32 count[2];
	for (u32 k = 0; k < 2; k++) {
		u32 w = 0;
#if C62EMU_TEST_DTT
		// 種の四角形。バンク2のチェッカーを、全面に貼る（最初のフレームは、バンク4が空で何も描かれないので、
		// 種がないと、DTTでコピーする絵が空のままになる）
		words[k][w++] = 0x9002;						// texture select
		words[k][w++] = (u16)TEX_BANK;
		const u32 seed = w++;
		for (u32 j = 0; j < 4; j++) {
			const u32 i = stripOrder[j];
			words[k][w++] = su[i];
			words[k][w++] = sv[i];
			words[k][w++] = (u16)px[i];
			words[k][w++] = (u16)py[i];
			words[k][w++] = 0;
		}
		words[k][seed] = (u16)((0x1000 | (0x4 << 8)) | (w - seed));
#endif
		words[k][w++] = 0x9002;						// texture select
		words[k][w++] = (u16)QUAD_BANK;
		words[k][w++] = 0x9302;						// PE control（TLEN、TLMはテクスチャ付きだけに効く）
		// PESも書く。このコマンドまでの描画が終わると、PESYNCが立つ 
		words[k][w++] = C6273_PE_CR_PES | TEST_PE_OLEN | ((kind == 1 || kind == 3) ? C6273_PE_CR_TLEN
			: (kind == 2) ? (C6273_PE_CR_TLEN | C6273_PE_CR_TLM)
			: 0);
		const u32 header = w++;						// 三角形コマンドのヘッダ（あとで長さを入れる）
		static const u32 optionOf[7] = { 0x4, 0x5, 0x5, 0x6, 0x8, 0x9, 0xa };
		const u32 option = optionOf[kind];
		const bool textured = (option <= 0x6);
		const bool vnor = (option == 0x5 || option == 0x9);	// 頂点法線
		const bool fnorm = (option == 0x6 || option == 0xa);	// 面法線
		const u32 vtx = strip ? 4 : 6;
		for (u32 j = 0; j < vtx; j++) {
			const u32 i = strip ? stripOrder[j] : tri[j / 3][j % 3];
			if (textured) {
				words[k][w++] = pu[i];
				words[k][w++] = pv[i];
			}
#if C62EMU_TEST_DTT
			words[k][w++] = (u16)(px[i] / 2);		// 前のフレームの絵を貼る四角形は、半分の大きさ 
			words[k][w++] = (u16)(py[i] / 2);
#else
			words[k][w++] = (u16)px[i];
			words[k][w++] = (u16)py[i];
#endif
			words[k][w++] = 0;
			if (vnor) {
				words[k][w++] = nrm[i][0];
				words[k][w++] = nrm[i][1];
				words[k][w++] = nrm[i][2];
			}
			// 面法線。ストリップは3頂点目以降に付く 
			if (fnorm && strip && j >= 2) {
				words[k][w++] = fnor[0];
				words[k][w++] = fnor[1];
				words[k][w++] = fnor[2];
			}
			// リストは、三角形の3頂点分のあとに付く（[頂点]x3,[fn]）
			if (fnorm && !strip && (j % 3) == 2) {
				words[k][w++] = fnor[0];
				words[k][w++] = fnor[1];
				words[k][w++] = fnor[2];
			}
		}
		words[k][header] = (u16)(((strip ? 0x1000 : 0x2000) | (option << 8)) | (w - header));
		count[k] = w;
	}
#else
	// 0=ライト無し(option4)、1=TLEN(option5)、2=TLEN+TLM(option5)、3=TLEN(option6。面法線)
	// strip: 真=三角形ストリップ、偽=三角形リスト
	const u32 kind = 3;
	const bool strip = false;

	u16 words[2][TEST_MACRO_WORDS_MAX];
	u32 count[2];
	for (u32 k = 0; k < 2; k++) {
		u32 w = 0;
		words[k][w++] = 0x9002;						// texture select
		words[k][w++] = (u16)TEX_BANK;
		words[k][w++] = 0x9302;						// PE control
		words[k][w++] = TEST_PE_OLEN | ((kind == 0) ? 0
			: (kind == 1 || kind == 3) ? C6273_PE_CR_TLEN
			: (C6273_PE_CR_TLEN | C6273_PE_CR_TLM));
		const u32 header = w++;						// 三角形コマンドのヘッダ（あとで長さを入れる）
		const u32 option = (kind == 0) ? 4 : (kind == 3) ? 6 : 5;
		const u32 vtx = strip ? 4 : 6;
		for (u32 j = 0; j < vtx; j++) {
			const u32 i = strip ? stripOrder[j] : tri[j / 3][j % 3];
			words[k][w++] = pu[i];
			words[k][w++] = pv[i];
			words[k][w++] = (u16)px[i];
			words[k][w++] = (u16)py[i];
			words[k][w++] = 0;
			if (option == 5) {			// 頂点法線
				words[k][w++] = nrm[i][0];
				words[k][w++] = nrm[i][1];
				words[k][w++] = nrm[i][2];
			}
			// option6の面法線。ストリップは3頂点目以降に付く 
			if (option == 6 && strip && j >= 2) {
				words[k][w++] = fnor[0];
				words[k][w++] = fnor[1];
				words[k][w++] = fnor[2];
			}
			// リストは、三角形の3頂点分のあとに付く（[u,v,x,y,z]x3,[fn]）
			if (option == 6 && !strip && (j % 3) == 2) {
				words[k][w++] = fnor[0];
				words[k][w++] = fnor[1];
				words[k][w++] = fnor[2];
			}
		}
		words[k][header] = (u16)(((strip ? 0x1000 : 0x2000) | (option << 8)) | (w - header));
		count[k] = w;
	}
#endif
#endif

#if C62EMU_TEST_LINE
	// ラインのテスト（Poly line、Line list）を、三角形のあとに続ける 
	for (u32 k = 0; k < 2; k++) {
		count[k] += BuildTestLines(&words[k][count[k]], TEST_MACRO_WORDS_MAX - count[k]);
	}
#endif
#if C62EMU_TEST_OVERLAY
	// Overlay LUTのテストを、続ける 
	for (u32 k = 0; k < 2; k++) {
		count[k] += BuildTestOverlay(&words[k][count[k]], TEST_MACRO_WORDS_MAX - count[k]);
	}
#endif

	// 長さを揃える（余りはNOP）
	const u32 total = (count[0] > count[1]) ? count[0] : count[1];
	for (u32 k = 0; k < 2; k++) {
		for (u32 w = count[k]; w < total; w++) {
			words[k][w] = 0x0000;
		}
		PlaceMacro(TEST_MACRO_BANK, k * TEST_MACRO_STRIDE, words[k], total);
	}
	mTestMacroWords = total;
}
#endif


}	// c6273
}	// c62emu
	
