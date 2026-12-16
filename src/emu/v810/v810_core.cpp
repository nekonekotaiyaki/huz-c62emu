//--------------------------------------------------------------------------------------------------
// File		: v810_core.cpp
// Desc		: V810 コア
//--------------------------------------------------------------------------------------------------
#include "v810_core.h"

// 割り込み受け付けの消費サイクル
// CAUTION: 手元の資料に値が無い。仮に1にしている
#define	V810_CYCLES_INT_ACCEPT	(1)

namespace c62emu {
namespace v810 {

//--------------------------------------------------------------------------------------------------
// Core
// Desc		: コンストラクタ
// Param	: バス
// Return	: なし
//--------------------------------------------------------------------------------------------------
Core::Core(IBus *bus)
{
	// 破棄しちゃだめ
	mCtx.setBus(bus);

	reset();
}
//--------------------------------------------------------------------------------------------------
// ~Core
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
Core::~Core()
{
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::reset()
{
	mCtx.reset();
	mCycles = 0llu;
	mBudget = 0;
	mIntAsserted = false;
	mIntLevel = 0;
	mNmiPin = false;
	mNmiPending = false;
}
//--------------------------------------------------------------------------------------------------
// setInt
// Desc		: INT ピン
// Param	: 要求を出しているかどうか
//			: 割り込みレベル（0-15）
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setInt(bool asserted, u32 level)
{
	mIntAsserted = asserted;
	mIntLevel = level & 0xf;
}
//--------------------------------------------------------------------------------------------------
// setNmi
// Desc		: NMI ピン
// Param	: 要求を出しているかどうか
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::setNmi(bool asserted)
{
	// CAUTION: 手元の資料にNMIがエッジかレベルかの記述が無い。立ち上がりで1回の要求としている
	if (asserted && !mNmiPin) {
		mNmiPending = true;
	}
	mNmiPin = asserted;
}
//--------------------------------------------------------------------------------------------------
// onClock
// Desc		: クロックを進める
// Param	: V810のクロックサイクル
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::onClock(u32 cycles)
{
	mBudget += (s32)cycles;
	while (mBudget > 0) {
		if (mCtx.isFatal()) {
			mBudget = 0;
			break;
		}

		// HALT中で割り込みも無いなら、残りのサイクルは待つだけ
		if (mCtx.isHalted() && !HasPendingInterrupt()) {
			mCycles += (u64)mBudget;
			mBudget = 0;
			break;
		}
		mBudget -= (s32)step();
	}
}
//--------------------------------------------------------------------------------------------------
// step
// Desc		: 命令を1つ進める
// Param	: なし
// Return	: 消費したサイクル
//--------------------------------------------------------------------------------------------------
u32 Core::step()
{
	if (mCtx.isFatal()) {
		return (0);
	}

	// 割り込みは命令の境目で受け付ける
	if (AcceptInterrupt()) {
		mCycles += V810_CYCLES_INT_ACCEPT;
		return (V810_CYCLES_INT_ACCEPT);
	}

	// HALT中は次の割り込みまで進まない
	if (mCtx.isHalted()) {
		mCycles += 1;
		return (1);
	}

	// アドレストラップ。PC が ADTRE と一致したら、その命令を実行する前に例外（復帰PCは現在のPC）
	// 優先順位は割り込みより下。例外で AE がクリアされる
	u32 trapPc = mCtx.getPc() & ~1u;
	bool trapEnable = (mCtx.getPsw() & V810_PSW_AE) != 0;
	if (trapEnable && trapPc == mCtx.getSreg(V810_SR_ADTRE)) {
		mCtx.raise(V810_EXC_CODE_ADTRAP, V810_EXC_ADDR_ADTRAP, trapPc);
		mCycles += 1;
		return (1);
	}

	// 毎回新しく作る
	Decoded d;
	Decode(&d);

	// 先に次の命令へ進める。分岐や例外ハンドラはこの値を上書きする
	mCtx.setPc(d.getPc() + d.getLen());
	mCtx.setCyc(GetBaseCycle(d.getOp()));

	GetHandler(d.getOp())(&mCtx, &d);

	mCtx.setReg(0, 0);

	// 命令フェッチ、ロード/ストアでバスが待たせた分を足す
	mCtx.setCyc(mCtx.getCyc() + mCtx.getBus()->waitCycles());
	mCycles += mCtx.getCyc();
	return (mCtx.getCyc());
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Decode
// Desc		: 命令のデコード
// Param	: デコード結果
// Return	: なし
//--------------------------------------------------------------------------------------------------
void Core::Decode(Decoded *d)
{
	u32 pc = mCtx.getPc() & ~1u;
	u16 hw = mCtx.fetch16(pc);
	u8 op = (u8)(hw >> 10);

	// d は作りたて（全フィールドが0）
	d->setPc(pc);
	d->setOp(op);
	d->setReg1(hw & 0x1f);
	d->setReg2((hw >> 5) & 0x1f);

	if (op >= 0x20 && op < 0x28) {

		// Format III（100 cccc ddddddddd）
		d->setLen(2);
		d->setCond((hw >> 9) & 0xf);
		d->setDisp(((s32)((u32)(hw & 0x1ff) << 23) >> 23) & ~1);
	}
	else if (op < 0x20) {

		// 16ビット命令
		d->setLen(2);
	}
	else {

		// 32ビット命令
		d->setLen(4);
		u16 hw2 = mCtx.fetch16(pc + 2);
		d->setImm16(hw2);
		d->setSub(hw2 >> 10);

		// JR、JAL は26ビットのディスプレースメント
		if (op == 0x2a || op == 0x2b) {
			u32 disp26 = ((u32)(hw & 0x3ff) << 16) | hw2;
			d->setDisp((((s32)(disp26 << 6)) >> 6) & ~1);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// HasPendingInterrupt
// Desc		: 割り込みの要求があるか（受け付けられるかどうかは問わない）
// Param	: なし
// Return	: 真・偽
//--------------------------------------------------------------------------------------------------
bool Core::HasPendingInterrupt()
{
	return (mNmiPending || mIntAsserted);
}
//--------------------------------------------------------------------------------------------------
// AcceptInterrupt
// Desc		: 割り込みの受け付け（ユーザーズ・マニュアル 6.2）
// Param	: なし
// Return	: 受け付けたら真
//--------------------------------------------------------------------------------------------------
bool Core::AcceptInterrupt()
{
	u32 psw = mCtx.getPsw();

	// NMI。NP=1 の間は要求を保持する
	if (mNmiPending && !(psw & V810_PSW_NP)) {
		mNmiPending = false;
		u32 ecr = mCtx.getSreg(V810_SR_ECR) & 0x0000FFFFu;
		mCtx.setSreg(V810_SR_FEPC, mCtx.getPc() & ~1u);
		mCtx.setSreg(V810_SR_FEPSW, psw);
		mCtx.setSreg(V810_SR_ECR, ecr | ((u32)V810_EXC_CODE_NMI << 16));
		mCtx.setPsw((psw | V810_PSW_NP | V810_PSW_ID) & ~V810_PSW_AE);
		mCtx.setPc(V810_EXC_ADDR_NMI);
		mCtx.setHalted(false);
		mCtx.setBstrBusy(false);
		return (true);
	}

	// INT。NP、EP、ID のどれかが立っているか、レベルがPSWのI3-I0より低いときは受け付けない
	if (mIntAsserted && !(psw & (V810_PSW_NP | V810_PSW_EP | V810_PSW_ID))) {
		u32 mask = (psw & V810_PSW_I_MASK) >> V810_PSW_I_SHIFT;
		if (mIntLevel >= mask) {
			u32 next = (mIntLevel < 15) ? (mIntLevel + 1) : 15;
			u32 newPsw = (psw | V810_PSW_EP | V810_PSW_ID) & ~V810_PSW_AE;
			newPsw = (newPsw & ~V810_PSW_I_MASK) | (next << V810_PSW_I_SHIFT);
			u32 ecr = mCtx.getSreg(V810_SR_ECR) & 0xFFFF0000u;
			mCtx.setSreg(V810_SR_EIPC, mCtx.getPc() & ~1u);
			mCtx.setSreg(V810_SR_EIPSW, psw);
			mCtx.setSreg(V810_SR_ECR, ecr | V810_EXC_CODE_INT(mIntLevel));
			mCtx.setPsw(newPsw);
			mCtx.setPc(V810_EXC_ADDR_INT(mIntLevel));
			mCtx.setHalted(false);
			mCtx.setBstrBusy(false);
			return (true);
		}
	}
	return (false);
}

}	// v810
}	// c62emu
