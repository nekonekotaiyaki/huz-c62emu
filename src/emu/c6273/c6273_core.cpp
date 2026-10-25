//--------------------------------------------------------------------------------------------------
// File		: c6273_core.cpp
// Desc		: AURORA コア 
//--------------------------------------------------------------------------------------------------
#include "c6273_core.h"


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
	mCmdBus = new CmdBus(mReg, mCmdFifo, mPixelFifo, mRasterizer);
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
	mReg->setReg(C6273_REG_CFG, 0x0000);
	mReg->setReg(C6273_REG_TECC, 0x0000);
	mReg->setReg(C6273_REG_RHIT, 0x0000);
	mReg->setReg(C6273_REG_MTST, 0x0000);

	// デバイスリセット 
	mCmdFifo->reset();
	mCmdBus->reset();
}
//--------------------------------------------------------------------------------------------------
// onClock
// Desc		: クロック 
// Param	: サイクル数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void Core::onClock(u32 cycles)
{
	// 時間を渡して、あとはバスに任せる 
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
	mReg->setReg(no, data);

	switch (no) {

	// command fifo port 
	case C6273_REG_CFIFO:
		mCmdFifo->push(data);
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
	return (mReg->getReg(no));
}

}	// c6273
}	// c62emu
	
