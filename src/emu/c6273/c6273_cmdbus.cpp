//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdbus.cpp
// Desc		: AURORA 仮想コマンドバス 
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdbus.h"
#include "cmdop/c6273_cmdop_0.h"
#include "cmdop/c6273_cmdop_1.h"
#include "cmdop/c6273_cmdop_2.h"
#include "cmdop/c6273_cmdop_3.h"
#include "cmdop/c6273_cmdop_4.h"
#include "cmdop/c6273_cmdop_6.h"
#include "cmdop/c6273_cmdop_7.h"
#include "cmdop/c6273_cmdop_8.h"
#include "cmdop/c6273_cmdop_9.h"
#include "cmdop/c6273_cmdop_a.h"
#include "cmdop/c6273_cmdop_c.h"
#include "cmdop/c6273_cmdop_d.h"
#include "cmdop/c6273_cmdop_e.h"
#include "cmdop/c6273_cmdop_f.h"

// ヘッダ 
#define	CMD_HEADER_OPCODE_SHIFT	(12)
#define	CMD_HEADER_OPTION_SHIFT	(8)
#define	CMD_HEADER_OPCODE_MASK	(0xf000)
#define	CMD_HEADER_OPTION_MASK	(0x0f00)
#define	CMD_HEADER_LENGTH_MASK	(0x00ff)

// ターミネーションコード 
#define	CMD_TERMINATION_WORD	(0xbeef)

namespace c62emu {
namespace c6273 {


//--------------------------------------------------------------------------------------------------
// CmdBus
// Desc		: コンストラクタ 
// Param	: レジスタ 
//			: FIFO
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdBus::CmdBus(Register *r, CmdFifo *fifo)
{
	// 破棄しちゃダメ 
	mReg = r;
	mFifo = fifo;

	// コマンドプロセッサ 
	mCmdProcessor = new CmdProcessor();

	// その他 
	mTE = new TE(this, mCmdProcessor);
	mState = State::Idle;
	mBodyCount = 0;

	// コマンドを登録 
	mCmdProcessor->entry(0x0, new CmdOp0());				// NOP
	mCmdProcessor->entry(0x1, new CmdOp1(mTE));				// Triangle strip
	mCmdProcessor->entry(0x2, new CmdOp2(mTE));				// Triangle list
	mCmdProcessor->entry(0x3, new CmdOp3(mTE));				// Poly line
	mCmdProcessor->entry(0x4, new CmdOp4(mTE));				// Line list
	mCmdProcessor->entry(0x6, new CmdOp6(nullptr));			// Put image
	mCmdProcessor->entry(0x7, new CmdOp7(nullptr));			// Read pixel
	mCmdProcessor->entry(0x8, new CmdOp8(mTE));				// Write TE register
	mCmdProcessor->entry(0x9, new CmdOp9(nullptr));			// Write PE register
	mCmdProcessor->entry(0xa, new CmdOpA(mTE, nullptr));	// Misc command
	mCmdProcessor->entry(0xc, new CmdOpC(mTE));				// Read TE register
	mCmdProcessor->entry(0xd, new CmdOpD(nullptr));			// Read PE register
	mCmdProcessor->entry(0xe, new CmdOpE(nullptr));			// Write LUT
	mCmdProcessor->entry(0xf, new CmdOpF(nullptr));			// Read LUT
}
//--------------------------------------------------------------------------------------------------
// ~CmdBus
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdBus::~CmdBus()
{
	delete mTE;
	delete mCmdProcessor;
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::reset()
{
	mCurrentDev = nullptr;
	mState = State::Idle;
	mBodyCount = 0;

	mCmdProcessor->reset();
	mTE->reset();
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 定期処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::process()
{
	u16 word;
	while (mFifo->pop(&word)) {
		switch (mState) {
		case State::Idle:
			HandleHeaderWord(word);
			break;

		case State::Body:
			if (mCurrentDev) {
				mCurrentDev->onPacket(word);
			}
			if (--mBodyCount == 0) {
				mState = State::Term;
			}
			break;

		case State::Term:
			// NTRM=1のとき、termination wordを省略可能。
			// 省略時はヘッダになっているはず。 
			if (word == CMD_TERMINATION_WORD) {
				mCurrentDev = nullptr;
				mState = State::Idle;
			}
			else if (mReg->getReg(C6273_REG_MSTAT) & C6273_MSTAT_NTRM) {
				mCurrentDev = nullptr;
				HandleHeaderWord(word);
			}
			else {
				// NTRM=0のとき、ターミネーションワードがないのでフォーマットエラー 
				mReg->SET_IRQ(C6273_INT_CSE);
				mCurrentDev = nullptr;
				mState = State::Idle;
			}
			break;

		case State::Hung:
			// ハングアップ。手動でリセットが呼ばれるまで抜けられない 
			break;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// onResult
// Desc		: 転送先デバイスからの結果受け取り 
// Param	: レジスタ番号 
//			: データ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::onResult(u8 no, u16 data)
{
	mReg->setReg(no, data);

	// 瞬時に終わる 
	if (no == C6273_REG_RDBK) {
		mReg->SET_IRQ(C6273_INT_RBDONE);
	}
}
//--------------------------------------------------------------------------------------------------
// onError
// Desc		: バスデバイスでエラーが発生した 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::onError()
{
}
//--------------------------------------------------------------------------------------------------
// onIrqRequest
// Desc		: IRQ要求が入った 
// Param	: IRQ
// Retuen	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::onIrqRequest(u16 kind)
{
	mReg->SET_IRQ(kind);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// RouteDevice
// Desc		: コマンドパケットの送り先を決める 
// Param	: opcode
//			: option
// Return	: 転送先デバイス 
//--------------------------------------------------------------------------------------------------
ICmdBusDevice *CmdBus::RouteDevice(u32 opcode, u32 option)
{
	switch (opcode) {
	case 0x1:	// Triangle strip
	case 0x2:	// Triangle list
	case 0x3:	// Poly line
	case 0x4:	// Line list
	case 0x8:	// write TE registers
	case 0xc:	// Read TE registers
		return (mTE);
	
	case 0x6:	// Put image
	case 0x7:	// Read pixel
	case 0x9:	// Write PE registers
	case 0xd:	// Read PE registers
		return (nullptr);

	case 0xe:	// Write LUT
	case 0xf:	// Read LUT
		return (nullptr);

	case 0xa:	// Misc command
		// option 0 = fill buffer
		// 残りのオプション（verrtex test / TE sync / matrix op / matrix copy）はTE 
		return ((option != 0) ? mTE : nullptr);
	
	default:
		// 0x0: NOP (呼び出し元でLength=0として処理）
		// 0x5, 0xb: reserved
		return (nullptr);
	}
}
void CmdBus::HandleHeaderWord(u16 word)
{
	u32 opcode = (word & CMD_HEADER_OPCODE_MASK) >> CMD_HEADER_OPCODE_SHIFT;
	u32 option = (word & CMD_HEADER_OPTION_MASK) >> CMD_HEADER_OPTION_SHIFT;
	u32 length = word & CMD_HEADER_LENGTH_MASK;

	// opcodeが0のときはNOP
	if (opcode == 0x0) {
		mCurrentDev = nullptr;
		mState = State::Idle;
	}

	// 可変長コマンドでLength=0の時、
	// エラーは検出されず、コマンド終了も検出されないまま継続する。 
	if (((opcode >= 0x1) && (opcode <= 0x4)) && (length == 0)) {
		mCurrentDev = nullptr;
		mState = State::Hung;
		return;
	}

	mCurrentDev = RouteDevice(opcode, option);

	// lengthはtermination wordを含んでいる 
	mBodyCount = length - 1;

   	// ヘッダをキック 
   	if (mCurrentDev) {
   		mCurrentDev->onPacket(word);
   	}
	mState = (mBodyCount > 0) ? State::Body : State::Term;	
}


}	// c6273
}	// c62emu

