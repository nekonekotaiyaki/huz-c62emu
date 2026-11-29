//--------------------------------------------------------------------------------------------------
// File		: c6273_core.cpp
// Desc		: AURORA コア 
//--------------------------------------------------------------------------------------------------
#include "c6273_core.h"
#include <stdio.h>

// タイミングレジスタのフィールド（HTIMとVTIMは同じ配置）
#define	TIM_SBLANK(r)	(((r) & C6273_HTIM_SHB_MASK) >> 7)	// SHB / SVB
#define	TIM_EBLANK(r)	((r) & C6273_HTIM_EHB_MASK)			// EHB / EVB

// ブランク開始までの追加クロック（マニュアルのi）。
// 256x240モードは6、320x200モード(WDM=1)は7 
#define	TIM_H_I(wide)	((wide) ? 7 : 6)

// FSC=0のときのVBlank数 
#define	FSC_ZERO_COUNT	(64)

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

	mReg = new Register();
	mCmdFifo = new CmdFifo(mReg);
	mPixelFifo = new PixelFifo();
	mTexBuff = new TextureBuffer();
	mMemCtrl = new MemoryController(mRasterizer);
	mMemCtrl->attachTextureBuffer(mTexBuff);
	mMemCtrl->attachCommandMacro(mReg, mCmdFifo);
	mCmdBus = new CmdBus(mReg, mCmdFifo, mPixelFifo, mRasterizer, mMemCtrl);
	
	// 内部カウンタ 
	mDot = 0;
	mRaster = 0;
	mVblRemain = 0;
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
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
	mVblRemain = 0;
	mHtim = mReg->getReg(C6273_REG_HTIM);
	mVtim = mReg->getReg(C6273_REG_VTIM);

	// デバイスリセット 
	mCmdFifo->reset();
	mCmdBus->reset();
	mMemCtrl->reset();

	// test: 当時のライブラリの初期化値
	mReg->setReg(C6273_REG_SCTL, C6273_SCTL_HRST);
	mReg->setReg(C6273_REG_ICLR, 0xffff);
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
	mMemCtrl->process();
	mCmdBus->onReceiveClock(cycles);
	mCmdBus->process();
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

	// 次のラスターで読むfrontなどをラッチする 
	mRasterizer->latchRaster((s32)mRaster - C62EMU_VIDEO_TOP_LINE);

#if C62EMU_DEBUG
	if (mRaster == (s32)C62EMU_VIDEO_TOP_LINE + 120) {
		const u16 swap[] = {0x9502, 0x0005};	// SWP=1, BSL=10(swap), SWV=0（Hblank）
		SendCommand(swap, 2);
	}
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
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: レジスタ書き込み 
// Param	: レジスタ番号 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeReg(u8 no, u16 data)
{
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
			mCmdBus->reset();
			mMemCtrl->abortCmt();
		}
		break;
	}
}
//--------------------------------------------------------------------------------------------------
// readReg
// Desc		: レジスタ読み出し 
// Param	: レジスタ番号 
// Return	: データ 
//--------------------------------------------------------------------------------------------------
u16 Core::readReg(u8 no)
{
	// RDBKが読まれたら、Read pixelの結果を、積んだ順に1つ進める。結果がなければ、前の値のまま。
	// CAUTION: 1回読むごとに1つ進むのは、CPUを作るときに、実機の動きに合わせて見直す 
	if (no == C6273_REG_RDBK) {
		u16 value;
		if (mRasterizer->pullReadBack(&value)) {
			mReg->setReg(C6273_REG_RDBK, value);
		}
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
// writeToTBuff
// Desc		: Texture bufferへのCPUダイレクトアクセス（書き込み）。
//			: バンクは、CMT bank selectレジスタ（CMTBK[4..0]）で、アクセスのたびに決まる。
//			: メモリコントローラーを通る。PEと同じ口なので、先に呼ばれたほうが先に実行される 
// Param	: パックモードか否か 
//			: 領域内のオフセット（パック: 0000〜FFFE、アンパック: 00000〜1FFFE） 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::writeToTBuff(bool packed, u32 offset, u16 data)
{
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
	const u16 pe_control[] = {0x9302, 0};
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
			0x9302, 0,
			// Triangle list（法線つき。ライトで I が変わる）。[c,x,y,z,nx,ny,nz] x3
			0x2116,
			0x0fc1, 0,            (u16)a,  0,  0x0000, 0x0000, 0x7fff,	// 正面向き
			0x0fc1, (u16)-16384, (u16)-a, 0,  0x5a82, 0x0000, 0x5a82,	// 45度
			0x0fc1, 16384,       (u16)-a, 0,  0x7fff, 0x0000, 0x0000,	// 横向き
			// PE control（シャドウ）
			0x9302, C6273_PE_CR_SDW,
			0x200d,
			0x0001, 0,           (u16)4096,  0,
			0x0001, (u16)-4096,  (u16)-4096, 0,
			0x0001, 4096,        (u16)-4096, 0,
		};
		PlaceMacro(TEST_MACRO_BANK, k * TEST_MACRO_STRIDE, list, sizeof(list) / sizeof(list[0]));
		mTestMacroWords = sizeof(list) / sizeof(list[0]);
	}
}
void Core::TestDraw()
{
	// 置いてあるコマンド列を起動する。前のCMTが残っていれば、ペンディングになる 
	static u32 sFlip = 0;
	sFlip ^= 1;
	KickMacro(TEST_MACRO_BANK, sFlip * TEST_MACRO_STRIDE, mTestMacroWords);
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
#endif


}	// c6273
}	// c62emu
	
