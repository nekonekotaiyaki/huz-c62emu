//--------------------------------------------------------------------------------------------------
// File		: v810_inst.h
// Desc		: V810 命令（デコード結果と命令表）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_V810_INST_H__
#define	__C62EMU_V810_INST_H__

#include "common/types.h"
#include "v810_reg.h"

namespace c62emu {
namespace v810 {

// デコード結果。1命令ごとにスタック上へ作る（使い回さない）。
// フィールドの意味は命令フォーマットによって変わる（ユーザーズ・マニュアル 5.1）。
// 作った時点で全フィールドが0になる。
class Decoded {
public:
	Decoded() {
		mPc = 0;
		mLen = 0;
		mOp = 0;
		mReg1 = 0;
		mReg2 = 0;
		mCond = 0;
		mSub = 0;
		mImm16 = 0;
		mDisp = 0;
	}

	// この命令のアドレス
	inline u32 getPc() const { return (mPc); }
	inline void setPc(u32 pc) { mPc = pc; }

	// 命令長（2 or 4）
	inline u32 getLen() const { return (mLen); }
	inline void setLen(u32 len) { mLen = len; }

	// 6bit オペコード
	inline u8 getOp() const { return (mOp); }
	inline void setOp(u8 op) { mOp = op; }

	// bit4-0（Format II では imm5、regID、ビットストリングのサブオペコードを兼ねる）
	inline u8 getReg1() const { return (mReg1); }
	inline void setReg1(u8 reg1) { mReg1 = reg1; }

	// bit9-5
	inline u8 getReg2() const { return (mReg2); }
	inline void setReg2(u8 reg2) { mReg2 = reg2; }

	// 条件分岐の条件（4bit）
	inline u8 getCond() const { return (mCond); }
	inline void setCond(u8 cond) { mCond = cond; }

	// Format VII のサブオペコード
	inline u8 getSub() const { return (mSub); }
	inline void setSub(u8 sub) { mSub = sub; }

	// 2つ目のハーフワード（Format V/VI）
	inline u16 getImm16() const { return (mImm16); }
	inline void setImm16(u16 imm16) { mImm16 = imm16; }

	// 条件分岐は disp9、JR/JAL は disp26（符号拡張済み、bit0は0）
	inline s32 getDisp() const { return (mDisp); }
	inline void setDisp(s32 disp) { mDisp = disp; }

private:
	u32	mPc;
	u32	mLen;
	u8	mOp;
	u8	mReg1;
	u8	mReg2;
	u8	mCond;
	u8	mSub;
	u16	mImm16;
	s32	mDisp;
};

// 命令関数。状態を持たない（static な関数だけ）。必要な値はすべて引数で受け取る
typedef void (*Handler)(Context *c, const Decoded *d);

// ビットストリング命令（opcode 011111）。サブオペコードは reg1 フィールド。v810_bstr.cpp
void BstrHandler(Context *c, const Decoded *d);

// 浮動小数点命令（opcode 111110）。サブオペコードは Decoded::sub。v810_fpp.cpp
void FppHandler(Context *c, const Decoded *d);

// 6bit オペコードから命令関数を引く。条件分岐は 100xxx の8エントリすべてが同じ関数
Handler GetHandler(u8 op);

// 命令の基本サイクル（ユーザーズ・マニュアル 表5-11 の最小値）
u32 GetBaseCycle(u8 op);

}	// v810
}	// c62emu

#endif	// __C62EMU_V810_INST_H__
