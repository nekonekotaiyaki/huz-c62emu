//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdbus.cpp
// Desc		: AURORA 仮想コマンドバス 
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdbus.h"
#include "c6273_timing.h"

// コマンドオペ  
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
//			: コマンドFIFO
//			: ピクセルFIFO 
//			: ラスタライザー 
//			: メモリコントローラー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdBus::CmdBus(
	Register *r,
	CmdFifo *cmdFifo,
	PixelFifo *pixelFifo,
	IAurRasterizer *rasterizer,
	MemoryController *memCtrl)
{
	// 破棄しちゃダメ 
	mReg = r;
	mCmdFifo = cmdFifo;
	mPixelFifo = pixelFifo;

	// コマンドプロセッサ  
	mCmdProcessor = new CmdProcessor();

	// プロセッサ 
	mTE = new TE(this, mCmdProcessor, rasterizer, pixelFifo);
	mPE = new PE(this, mCmdProcessor, rasterizer, pixelFifo);

	// PEをメモリコントローラーに接続 
	memCtrl->attachPE(mPE);
	mTE->attachPE(mPE);
	mPE->attachReceiver(memCtrl);

	// その他 
	mCurrentDev = nullptr;
	mCurrentOpcode = 0;
	mCurrentOption = 0;
	mState = State::Idle;
	mCycles = 0;
	mTeDebt = 0;
	mRzDebt = 0;
	mFrameSyncIdle = false;

	// コマンドを登録 
	mCmdProcessor->entry(0x0, new CmdOp0());				// NOP
	mCmdProcessor->entry(0x1, new CmdOp1(mTE));				// Triangle strip
	mCmdProcessor->entry(0x2, new CmdOp2(mTE));				// Triangle list
	mCmdProcessor->entry(0x3, new CmdOp3(mTE));				// Poly line
	mCmdProcessor->entry(0x4, new CmdOp4(mTE));				// Line list
	mCmdProcessor->entry(0x6, new CmdOp6(mPE));				// Put image
	mCmdProcessor->entry(0x7, new CmdOp7(mPE));				// Read pixel
	mCmdProcessor->entry(0x8, new CmdOp8(mTE));				// Write TE register
	mCmdProcessor->entry(0x9, new CmdOp9(mPE));				// Write PE register
	mCmdProcessor->entry(0xa, new CmdOpA(mTE, mPE));		// Misc command
	mCmdProcessor->entry(0xc, new CmdOpC(mTE));				// Read TE register
	mCmdProcessor->entry(0xd, new CmdOpD(mPE));				// Read PE register
	mCmdProcessor->entry(0xe, new CmdOpE(mPE));				// Write LUT
	mCmdProcessor->entry(0xf, new CmdOpF(mPE));				// Read LUT
}
//--------------------------------------------------------------------------------------------------
// ~CmdBus
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CmdBus::~CmdBus()
{
	delete mCmdProcessor;
	delete mTE;
	delete mPE;
}
//--------------------------------------------------------------------------------------------------
// restart
// Desc		: ソフトリスタート（SRST）。メモリーコントローラ部を除くすべてのステートマシンとFIFOの内容を
//			: クリアする。プログラマブルな各種レジスタ（TE、PEのレジスタを含む）の内容は変更されない
//			: （2.3.14）。Frame syncのアイドル状態は、ここで抜ける 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::restart()
{
	mCurrentDev = nullptr;
	mState = State::Idle;
	mCycles = 0;
	mTeDebt = 0;
	mRzDebt = 0;
	mFrameSyncIdle = false;

	mCmdProcessor->reset();
	mPE->restart();
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: ハードリセット（HRST）。
//			: ステートマシンとFIFOのクリアに加え、TE、PEのレジスタを初期値にする 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::reset()
{
	restart();
	mTE->reset();
	mPE->reset();
}
//--------------------------------------------------------------------------------------------------
// process
// Desc		: 定期処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::process()
{
	RunCommands();
	PayDebt();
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
// onCost
// Desc		: 転送先デバイスの処理時間を加算 
// Param	: 時間の出どころ 
//			: クロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::onCost(CmdCostKind kind, u32 clocks)
{
	mCycles -= (s32)clocks;
	if (kind == CmdCostKind::TE) {
		mTeDebt += clocks;
	}
	else {
		mRzDebt += clocks;
	}
}
//--------------------------------------------------------------------------------------------------
// onFrameSync
// Desc		: Auto swap modeのFrame sync。TEとラスタライザは全動作を中断してアイドル状態になる。
//			: 課金されて経過していない時間は、中断した仕事の分なので捨てる。
//			: PEは、実行中のピクセル処理を完了してから、アイドル状態になる（RunCommands）。
//			: アイドル状態から抜けるのは、SRST（Status control register）のとき 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::onFrameSync()
{
	mFrameSyncIdle = true;
	mTeDebt = 0;
	mRzDebt = 0;
}
//--------------------------------------------------------------------------------------------------
// onReceiveClock
// Desc		: 使える時間を受け取る 
// Param	: クロック数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::onReceiveClock(u32 cycles)
{
	mCycles += (s32)cycles;
	if (!mFrameSyncIdle) {
		mPE->onReceiveClock(cycles);
	}
	PayDebt();
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// RunCommands
// Desc		: PEを進め、持ち時間のあるかぎり、コマンドを実行する 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::RunCommands()
{
	// Frame syncのアイドル状態は、SRSTまで抜けない。TEもPEも進めない。
	// 待っていた時間は戻らない（貯めない）。
	// CAUTION: PEは、実行中のピクセル処理を完了してからアイドルになる（マニュアル）が、
	// 1ピクセル分の時間は無視して、その場で止める。Pixel FIFOに残った仕事は、SRSTでクリアされる 
	if (mFrameSyncIdle) {
		mCycles = 0;
		return;
	}

	// PEの別の段として自分の時間で進む 
	mPE->process();

	while (mCycles > 0) {

		// TE hold中は、コマンドを取り出さない。待っていた時間は戻らない（貯めない）。
		// CAUTION: Command FIFOの制御ステートマシンはTEの中にある（Error status register: TE_s123idle）ため、
		// TEがHoldすると、コマンドの取り出し全体が止まるとした。マニュアルに記述がない。
		// また、Hold解除後は、Hold直前の処理を継続する機能はなく、ソフトリスタートが必要（2.3.18.1）。
		// 継続した場合の実機の動作は不明だが、ここでは、止めていたところから進める 
		if (IsTeHeld()) {
			mCycles = 0;
			return;
		}

		// ピクセルFIFOが詰まっているあいだは次のコマンドを取らない。
		// TEに入るとラスタライザまで止められないため、取り出す前に止める。
		// 待っていた時間は戻らない（貯めない）
		if (!mPixelFifo->hasSpace()) {
			mCycles = 0;
			return;
		}

		// 実行中のコマンドの次のワードを、デバイスが受け取れないあいだは取り出さない
		// （frame control registerの書き込みとMCのBusy。Appendix A）。待った時間は貯めない 
		if ((mState == State::Body) && mCurrentDev && mCurrentDev->isBlocked(mCurrentOpcode, mCurrentOption)) {
			mCycles = 0;
			return;
		}

		u16 word;
		if (!mCmdFifo->pop(&word)) {
			mCycles = 0;	// 仕事がなかった時間は貯めない 
			return;
		}

		// FIFOから１ワード取り出す時間 
		mCycles -= C6273_CLK_CMD_WORD;
		DispatchWord(word);
	}
}
//--------------------------------------------------------------------------------------------------
// IsTeHeld
// Desc		: TEがHold中か（TE code control register: TEHLD） 
// Param	: なし 
// Return	: 真=Hold中 
//--------------------------------------------------------------------------------------------------
bool CmdBus::IsTeHeld()
{
	return ((mReg->getReg(C6273_REG_TECC) & C6273_TECC_TEHLD) != 0);
}
//--------------------------------------------------------------------------------------------------
// PayDebt
// Desc		: 経過した時間の分、課金された時間を減らす。バスの持ち時間（mCycles）が負の間は、
//			: その分だけ時間が残っている。古い順（TE、ラスタライザ）に払う。
// Param	: なし 
// Return	: なし 
// CAUTION	: コマンドを取り出す時間（C6273_CLK_CMD_WORD）も、mCyclesから引かれる。
//			: その分は、TEとラスタライザのどちらにも数えないので、課金の内訳は、数クロックずれる 
//--------------------------------------------------------------------------------------------------
void CmdBus::PayDebt()
{
	u32 total = (mCycles < 0) ? (u32)(-mCycles) : 0;
	u32 debt = mTeDebt + mRzDebt;
	if (debt <= total) {
		return;
	}
	u32 pay = debt - total;
	u32 te = (pay < mTeDebt) ? pay : mTeDebt;
	mTeDebt -= te;
	pay -= te;
	mRzDebt -= pay;
}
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
		return (mPE);

	case 0xe:	// Write LUT
	case 0xf:	// Read LUT
		return (mPE);

	case 0xa:	// Misc command
		// option 0 = fill buffer
		// 残りのオプション（verrtex test / TE sync / matrix op / matrix copy）はTE 
		if (option == 0) {
			return (mPE);
		}
		return (mTE);
	
	default:
		// 0x0: NOP (呼び出し元でLength=0として処理）
		// 0x5, 0xb: reserved
		return (nullptr);
	}
}
//--------------------------------------------------------------------------------------------------
// DispatchWord
// Desc		: FIFOから取り出した1ワードを、バスの状態に応じて処理する 
// Param	: ワード 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::DispatchWord(u16 word)
{
	switch (mState) {
	case State::Idle:
		HandleHeaderWord(word);
		break;
	case State::Body:
		{
			s32 status = mCurrentDev->onPacket(word);
			if (status == C6273_CMD_OP_STAT_COMPLETE) {
				mState = State::Term;
			}
		}
		break;
	case State::Term:
		HandleTermination(word);
		break;
	case State::Hung:
		// ハングアップ。手動でリセットが呼ばれるまで抜けられない 
		break;
	}
	
#if 0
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
#endif
}
//--------------------------------------------------------------------------------------------------
// HandleHeaderWord
// Desc		: コマンドヘッダ処理 
// Param	: コマンド 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::HandleHeaderWord(u16 word)
{
	u32 opcode = (word & CMD_HEADER_OPCODE_MASK) >> CMD_HEADER_OPCODE_SHIFT;
	u32 option = (word & CMD_HEADER_OPTION_MASK) >> CMD_HEADER_OPTION_SHIFT;
	u32 length = word & CMD_HEADER_LENGTH_MASK;

	// opcodeが0のときはNOP
	if (opcode == 0x0) {
		mCurrentDev = nullptr;
		mState = State::Idle;
		return;
	}

	// 可変長コマンドでLength=0の時、
	// エラーは検出されず、コマンド終了も検出されないまま継続する。 
	if (((opcode >= 0x1) && (opcode <= 0x4)) && (length == 0)) {
		mCurrentDev = nullptr;
		mState = State::Hung;
		return;
	}

	// コマンドの送り先 
	mCurrentDev = RouteDevice(opcode, option);
	mCurrentOpcode = opcode;
	mCurrentOption = option;

	// フォーマットエラー 
   	if (!mCurrentDev || (length == 0)) {
		mReg->SET_IRQ(C6273_INT_CSE);
		mCurrentDev = nullptr;
		mState = State::Idle;
		return;
	}

	s32 status = mCurrentDev->onPacket(word);
	mState = (status == C6273_CMD_OP_STAT_COMPLETE) ? State::Term : State::Body;	
}
//--------------------------------------------------------------------------------------------------
// HandleTermination
// Desc		: コマンドターミネーション処理 
// Param	: コマンド 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void CmdBus::HandleTermination(u16 word)
{
	if (word == CMD_TERMINATION_WORD) {
		mCurrentDev = nullptr;
		mState = State::Idle;
		return;
	}

	if (mReg->getReg(C6273_REG_MSTAT) & C6273_MSTAT_NTRM) {

		// NTRM=1のとき、termination wordを省略可能。
		// 省略時はヘッダになっているはず。 
		mCurrentDev = nullptr;
		HandleHeaderWord(word);
	}
	else {
		// NTRM=0のとき、ターミネーションワードがないのでフォーマットエラー 
		mReg->SET_IRQ(C6273_INT_CSE);
		mCurrentDev = nullptr;
		mState = State::Idle;
	}
}


}	// c6273
}	// c62emu

