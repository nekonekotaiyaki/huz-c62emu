//--------------------------------------------------------------------------------------------------
// File		: v810_inst.cpp
// Desc		: V810 命令 
//--------------------------------------------------------------------------------------------------
#include <stdint.h>
#include "v810_inst.h"

namespace c62emu {
namespace v810 {

// ---------------------------------------------------------------------------------------------
// 補助
// ---------------------------------------------------------------------------------------------
static inline s32 sext5 (u32 v) { return (s32)(v << 27) >> 27; }
static inline s32 sext9 (u32 v) { return (s32)(v << 23) >> 23; }
static inline s32 sext16(u32 v) { return (s32)(v << 16) >> 16; }
static inline s32 sext26(u32 v) { return (s32)(v << 6) >> 6; }

// 実効アドレス： GR[reg1] + sign-extend(disp16)
static inline u32 ea(Context *c, const Decoded *d)
{
	return c->getReg(d->getReg1()) + (u32)sext16(d->getImm16());
}

// ---------------------------------------------------------------------------------------------
// 条件（Table 5-10）。関数ポインタ表で引く
// ---------------------------------------------------------------------------------------------
typedef bool (*CondFn)(u32 psw);
static inline bool fS (u32 p) { return (p & V810_PSW_S) != 0; }
static inline bool fOV(u32 p) { return (p & V810_PSW_OV) != 0; }
static inline bool fCY(u32 p) { return (p & V810_PSW_CY) != 0; }
static inline bool fZ (u32 p) { return (p & V810_PSW_Z) != 0; }
static bool cV  (u32 p) { return fOV(p); }
static bool cNV (u32 p) { return !fOV(p); }
static bool cC  (u32 p) { return fCY(p); }
static bool cNC (u32 p) { return !fCY(p); }
static bool cZ  (u32 p) { return fZ(p); }
static bool cNZ (u32 p) { return !fZ(p); }
static bool cNH (u32 p) { return fCY(p) || fZ(p); }
static bool cH  (u32 p) { return !(fCY(p) || fZ(p)); }
static bool cN  (u32 p) { return fS(p); }
static bool cP  (u32 p) { return !fS(p); }
static bool cT  (u32 p) { (void)p; return true; }
static bool cF  (u32 p) { (void)p; return false; }
static bool cLT (u32 p) { return fS(p) != fOV(p); }
static bool cGE (u32 p) { return fS(p) == fOV(p); }
static bool cLE (u32 p) { return (fS(p) != fOV(p)) || fZ(p); }
static bool cGT (u32 p) { return !((fS(p) != fOV(p)) || fZ(p)); }

static const CondFn sCond[16] = {
	cV,  cC,  cZ,  cNH, cN,  cT,  cLT, cLE,		// 0000-0111
	cNV, cNC, cNZ, cH,  cP,  cF,  cGE, cGT,		// 1000-1111
};

// ---------------------------------------------------------------------------------------------
// 命令（すべて static。状態を持たない）
// ---------------------------------------------------------------------------------------------
// 予約
static void opIllegal(Context *c, const Decoded *d)
{
	c->raise(V810_EXC_CODE_ILLEGAL, V810_EXC_ADDR_ILLEGAL, d->getPc());
}

// ---- Format I / II : 転送・算術・論理 ----
// 命令の関数は、reg1 / reg2 の値を先にスタックへ取り出してから計算する
//   src: GR[reg1]、dst: GR[reg2]
static void opMovR(Context *c, const Decoded *d)
{
	c->setReg(d->getReg2(), c->getReg(d->getReg1()));
}
static void opMovI(Context *c, const Decoded *d)
{
	c->setReg(d->getReg2(), (u32)sext5(d->getReg1()));
}

static void opAddR(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->setReg(d->getReg2(), c->add32(dst, src));
}
static void opAddI(Context *c, const Decoded *d)
{
	u32 imm = (u32)sext5(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->setReg(d->getReg2(), c->add32(dst, imm));
}
static void opSubR(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->setReg(d->getReg2(), c->sub32(dst, src));
}
static void opCmpR(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->sub32(dst, src);
}
static void opCmpI(Context *c, const Decoded *d)
{
	u32 imm = (u32)sext5(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->sub32(dst, imm);
}

static void opSetf(Context *c, const Decoded *d)
{
	bool cond = sCond[d->getReg1() & 0xF](c->getPsw());
	c->setReg(d->getReg2(), cond ? 1 : 0);
}

static void opShlR(Context *c, const Decoded *d)
{
	c->shl(d->getReg2(), c->getReg(d->getReg1()) & 31);
}
static void opShlI(Context *c, const Decoded *d)
{
	c->shl(d->getReg2(), d->getReg1());
}
static void opShrR(Context *c, const Decoded *d)
{
	c->shr(d->getReg2(), c->getReg(d->getReg1()) & 31);
}
static void opShrI(Context *c, const Decoded *d)
{
	c->shr(d->getReg2(), d->getReg1());
}
static void opSarR(Context *c, const Decoded *d)
{
	c->sar(d->getReg2(), c->getReg(d->getReg1()) & 31);
}
static void opSarI(Context *c, const Decoded *d)
{
	c->sar(d->getReg2(), d->getReg1());
}

static void opOrR(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->storeLogic(d->getReg2(), dst | src);
}
static void opAndR(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->storeLogic(d->getReg2(), dst & src);
}
static void opXorR(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	u32 dst = c->getReg(d->getReg2());
	c->storeLogic(d->getReg2(), dst ^ src);
}
static void opNotR(Context *c, const Decoded *d)
{
	c->storeLogic(d->getReg2(), ~c->getReg(d->getReg1()));
}

// 乗除算。上位32bit／剰余は r30
static void opMul(Context *c, const Decoded *d)
{
	s64 src = (s32)c->getReg(d->getReg1());
	s64 dst = (s32)c->getReg(d->getReg2());
	s64 w = dst * src;
	u32 lo = (u32)w;
	u32 hi = (u32)((u64)w >> 32);
	c->setReg(30, hi);		// reg2 が r30 のときは下位が残る（reg2を後で書く）
	c->setReg(d->getReg2(), lo);
	c->updateZsov(lo, w != (s64)(s32)lo);
}
static void opMulu(Context *c, const Decoded *d)
{
	u64 src = c->getReg(d->getReg1());
	u64 dst = c->getReg(d->getReg2());
	u64 w = dst * src;
	u32 lo = (u32)w;
	u32 hi = (u32)(w >> 32);
	c->setReg(30, hi);
	c->setReg(d->getReg2(), lo);
	c->updateZsov(lo, hi != 0);
}
static void opDiv(Context *c, const Decoded *d)
{
	s32 a = (s32)c->getReg(d->getReg2());
	s32 b = (s32)c->getReg(d->getReg1());
	if (b == 0) {			// ゼロ除算例外。レジスタ・フラグは変化しない
		c->raise(V810_EXC_CODE_ZERODIV, V810_EXC_ADDR_ZERODIV, d->getPc());
		return;
	}
	s32 q, rem;
	bool ov = false;
	if (a == (s32)0x80000000 && b == -1) {
		q = a;
		rem = 0;
		ov = true;
	} else {
		q = a / b;
		rem = a % b;		// 剰余の符号は被除数と同じ（Cの規則と一致）
	}
	c->setReg(30, (u32)rem);
	c->setReg(d->getReg2(), (u32)q);
	c->updateZsov((u32)q, ov);
}
static void opDivu(Context *c, const Decoded *d)
{
	u32 a = c->getReg(d->getReg2());
	u32 b = c->getReg(d->getReg1());
	if (b == 0) {
		c->raise(V810_EXC_CODE_ZERODIV, V810_EXC_ADDR_ZERODIV, d->getPc());
		return;
	}
	c->setReg(30, a % b);
	c->setReg(d->getReg2(), a / b);
	c->updateZsov(a / b, false);
}

// ---- Format V : 16bit即値 ----
static void opMovea(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	c->setReg(d->getReg2(), src + (u32)sext16(d->getImm16()));
}
static void opAddi(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	c->setReg(d->getReg2(), c->add32(src, (u32)sext16(d->getImm16())));
}
static void opMovhi(Context *c, const Decoded *d)
{
	u32 src = c->getReg(d->getReg1());
	c->setReg(d->getReg2(), src + ((u32)d->getImm16() << 16));
}
static void opOri(Context *c, const Decoded *d)
{
	c->storeLogic(d->getReg2(), c->getReg(d->getReg1()) | d->getImm16());
}
static void opAndi(Context *c, const Decoded *d)
{
	c->storeLogic(d->getReg2(), c->getReg(d->getReg1()) & d->getImm16());
}
static void opXori(Context *c, const Decoded *d)
{
	c->storeLogic(d->getReg2(), c->getReg(d->getReg1()) ^ d->getImm16());
}

// ---- 分岐 ----
// 呼び出し時点で c->getPc() は「次の命令」。分岐先は d->getPc() 基準
static void opJmp(Context *c, const Decoded *d)
{
	c->setPc(c->getReg(d->getReg1()) & ~1u);
}
static void opJr(Context *c, const Decoded *d)
{
	c->setPc(d->getPc() + (u32)d->getDisp());
}
static void opJal(Context *c, const Decoded *d)
{
	c->setReg(31, d->getPc() + 4);
	c->setPc(d->getPc() + (u32)d->getDisp());
}
static void opBcond(Context *c, const Decoded *d)
{
	if (sCond[d->getCond()](c->getPsw())) {
		c->setPc(d->getPc() + (u32)d->getDisp());
		c->setCyc(3);			// 分岐成立は3クロック
	}
}

// ---- ロード／ストア ----
// アドレスの下位ビットは捨てる（ハーフワードは bit0、ワードは bit1-0）
static void opLdB(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d);
	c->setReg(d->getReg2(), (u32)(s32)(int8_t)c->getBus()->read8(adr));
}
static void opLdH(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~1u;
	c->setReg(d->getReg2(), (u32)(s32)(int16_t)c->getBus()->read16(adr));
}
static void opLdW(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~3u;
	c->setReg(d->getReg2(), c->getBus()->read32(adr));
}
static void opStB(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d);
	c->getBus()->write8(adr, (u8)c->getReg(d->getReg2()));
}
static void opStH(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~1u;
	c->getBus()->write16(adr, (u16)c->getReg(d->getReg2()));
}
static void opStW(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~3u;
	c->getBus()->write32(adr, c->getReg(d->getReg2()));
}

// I/O空間
static void opInB(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d);
	c->setReg(d->getReg2(), c->getBus()->in8(adr));
}
static void opInH(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~1u;
	c->setReg(d->getReg2(), c->getBus()->in16(adr));
}
static void opInW(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~3u;
	c->setReg(d->getReg2(), c->getBus()->in32(adr));
}
static void opOutB(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d);
	c->getBus()->out8(adr, (u8)c->getReg(d->getReg2()));
}
static void opOutH(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~1u;
	c->getBus()->out16(adr, (u16)c->getReg(d->getReg2()));
}
static void opOutW(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~3u;
	c->getBus()->out32(adr, c->getReg(d->getReg2()));
}

static void opCaxi(Context *c, const Decoded *d)
{
	u32 adr = ea(c, d) & ~3u;
	u32 tmp = c->getBus()->read32(adr);
	u32 cmp = c->getReg(d->getReg2());
	c->sub32(cmp, tmp);
	c->getBus()->write32(adr, (cmp == tmp) ? c->getReg(30) : tmp);
	c->setReg(d->getReg2(), tmp);
}

// ---- システム ----
static void opLdsr(Context *c, const Decoded *d)
{
	// reg1 フィールドがシステムレジスタ番号 
	u32 v = c->getReg(d->getReg2());
	switch (d->getReg1()) {
	case V810_SR_EIPC:
	case V810_SR_FEPC:
		c->setSreg(d->getReg1(), v & ~1u);
		break;
	case V810_SR_EIPSW:
	case V810_SR_FEPSW:
	case V810_SR_PSW:
		c->setSreg(d->getReg1(), v & V810_PSW_WRITABLE_MASK);
		break;
	case V810_SR_CHCW:

		// ICE 以外は読むと0。書き込みで clear / dump / restore を実行する（SA は CEN/CEC と同じ bit31-8）
		c->setSreg(V810_SR_CHCW, v & V810_CHCW_ICE);
		c->icache()->setEnabled(((v & V810_CHCW_ICE) != 0));
		if (v & V810_CHCW_ICR) {
			c->icache()->restore(c->getBus(), v);
		}
		if (v & V810_CHCW_ICD) {
			c->icache()->dump(c->getBus(), v);
		}
		if (v & V810_CHCW_ICC) {
			u32 cen = (v >> V810_CHCW_CEN_SHIFT) & 0xFFF;
			u32 cec = (v >> V810_CHCW_CEC_SHIFT) & 0xFFF;
			c->icache()->clear(cen, cec);
		}
		break;
	case V810_SR_ADTRE:
		c->setSreg(d->getReg1(), v & ~1u);
		break;
	default:
		// ECR、PIR、TKCW は読み出し専用。予約レジスタへの書き込みは動作不定（無視する）
		break;
	}
}
static void opStsr(Context *c, const Decoded *d)
{
	c->setReg(d->getReg2(), c->getSreg(d->getReg1() & 31));
}
static void opHalt(Context *c, const Decoded *d) { (void)d; c->setHalted(true); }
static void opTrap(Context *c, const Decoded *d)
{
	// imm5(reg1)。0x0n → FFFFFFA0、0x1n → FFFFFFB0。復帰PCは次の命令 
	c->raise(V810_EXC_CODE_TRAP(d->getReg1()), V810_EXC_ADDR_TRAP(d->getReg1()), d->getPc() + 2);
}
static void opReti(Context *c, const Decoded *d)
{
	(void)d;
	if (c->getPsw() & V810_PSW_NP) {
		c->setPc(c->getSreg(V810_SR_FEPC));
		c->setPsw(c->getSreg(V810_SR_FEPSW));
	} else {
		c->setPc(c->getSreg(V810_SR_EIPC));
		c->setPsw(c->getSreg(V810_SR_EIPSW));
	}
}

// ---------------------------------------------------------------------------------------------
// 命令表（6bit opcode → ハンドラ）。Bcond は 100xxx の8エントリすべてが opBcond
// ---------------------------------------------------------------------------------------------
static const Handler sTable[64] = {

	// 000xxx Format I
	opMovR, opAddR, opSubR, opCmpR, opShlR, opShrR, opJmp,  opSarR,
	opMul,  opDiv,  opMulu, opDivu, opOrR,  opAndR, opXorR, opNotR,

	// 010xxx Format II
	opMovI, opAddI, opSetf, opCmpI, opShlI, opShrI, opIllegal, opSarI,
	opTrap, opReti, opHalt, opIllegal, opLdsr, opStsr, opIllegal, BstrHandler,

	// 100xxx Format III
	opBcond, opBcond, opBcond, opBcond, opBcond, opBcond, opBcond, opBcond,

	// 101xxx Format V / IV
	opMovea, opAddi, opJr,   opJal,  opOri,  opAndi, opXori, opMovhi,

	// 110xxx Format VI
	opLdB,  opLdH,  opIllegal, opLdW, opStB, opStH,  opIllegal, opStW,

	// 111xxx Format VI / VII
	opInB,  opInH,  opCaxi, opInW,  opOutB, opOutH, FppHandler, opOutW,
};

// 命令ごとの基本サイクル（表5-11 の最小値）。LD/IN は単独実行の3クロックとして扱う 
// CAUTION: 直前の命令とのパイプライン干渉（LDの連続で2クロックなど）、バス幅、ウェイトは含まない 
u32 GetBaseCycle(u8 op)
{
	switch (op) {
	case 0x06: case 0x2A: case 0x2B: return (3);	// JMP、JR、JAL
	case 0x08: case 0x0A: return (13);				// MUL、MULU
	case 0x09: return (38);							// DIV
	case 0x0B: return (36);							// DIVU
	case 0x18: return (15);							// TRAP
	case 0x19: return (10);							// RETI
	case 0x30: case 0x31: case 0x33: return (3);	// LD.B/H/W
	case 0x38: case 0x39: case 0x3B: return (3);	// IN.B/H/W
	case 0x3A: return (22);							// CAXI（32bitバス）
	default: return (1);
	}
}
//--------------------------------------------------------------------------------------------------
// GetHandler
// Desc		: 命令関数を引く 
// Param	: 6bitオペコード 
// Return	: 命令関数 
//--------------------------------------------------------------------------------------------------
Handler GetHandler(u8 op)
{
	return (sTable[op & 0x3f]);
}

}	// v810
}	// c62emu
