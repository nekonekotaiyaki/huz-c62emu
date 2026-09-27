//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdfifo.cpp
// Desc		: AURORA コマンドFIFO 
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdfifo.h"

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// CmdFifo
// Desc		: コンストラクタ 
// Param	: レジスタ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdFifo::CmdFifo(Register *r)
{
	// 破棄しちゃダメ  
	mReg = r;

	mHead = 0;
	mTail = 0;
	mCount = 0;
}
//--------------------------------------------------------------------------------------------------
// ~CmdFifo
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdFifo::~CmdFifo()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdFifo::reset()
{
	mHead = 0;
	mTail = 0;
	mCount = 0;

	mReg->SET_AFW(C6273_CMDFIFO_DEPTH);
	mReg->SET_IRQ(C6273_INT_AEMP);
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 定期処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdFifo::process()
{
	// NOP
}
//--------------------------------------------------------------------------------------------------
// push
// Desc		: コマンドを積む 
// Param	: データ 
// Return	: 真=成功 
//			: 偽=失敗 
//--------------------------------------------------------------------------------------------------
bool CmdFifo::push(u16 data)
{
	// オーバーフロー 
	if (mCount >= C6273_CMDFIFO_DEPTH) {
		mReg->SET_IRQ(C6273_INT_OVF);
		return (false);
	}

	// FIFOに積む 
	mBuffer[mTail] = data;
	mTail = (mTail + 1) % C6273_CMDFIFO_DEPTH;
	mCount++;

	// 現在のAFWを設定 
	u16 afw = (u16)(C6273_CMDFIFO_DEPTH - mCount);
	mReg->SET_AFW(afw);

	// FIFO control regの設定をチェック
	// AEMPWD（almost empty words）割り込み発生するときの値  
	// AFLWD（almost full words）割り込み発生するときの値  
	u16 cr = mReg->getReg(C6273_REG_CFCTL);
	u16 aempwd = (u16)(cr & C6273_CFCTL_AEMPWD_MASK) >> C6273_CFCTL_AEMPWD_SHIFT;
	u16 aflwd = (u16)(cr & C6273_CFCTL_AFLWD_MASK);

	// 割り込み発生 
	if (afw >= aempwd) {
		mReg->SET_IRQ(C6273_INT_AEMP);
	}
	if (afw <= aflwd) {
		mReg->SET_IRQ(C6273_INT_AFL);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// pop
// Desc		: コマンドを抜く 
// Param	: 受取先ポインタ 
// Return	: 真=成功 
//			: 偽=失敗 
//--------------------------------------------------------------------------------------------------
bool CmdFifo::pop(u16 *data)
{
	// 積まれていない 
	if (mCount == 0) {
		return (false);
	}

	// 抜く 
	*data = mBuffer[mHead];
	mHead = (mHead + 1) % C6273_CMDFIFO_DEPTH;
	mCount--;

	// 現在のAFWを設定 
	u16 afw = (u16)(C6273_CMDFIFO_DEPTH - mCount);
	mReg->SET_AFW(afw);

	// FIFO control regの設定をチェック
	// AEMPWD（almost empty words）割り込み発生するときの値  
	u16 cr = mReg->getReg(C6273_REG_CFCTL);
	u16 aempwd = (u16)(cr & C6273_CFCTL_AEMPWD_MASK) >> C6273_CFCTL_AEMPWD_SHIFT;
	u16 aflwd = (u16)(cr & C6273_CFCTL_AFLWD_MASK);
	
	// 割り込み発生 
	if (afw >= aempwd) {
		mReg->SET_IRQ(C6273_INT_AEMP);
	}
	return (true);
}

}	// c6273
}	// c62emu

