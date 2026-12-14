//--------------------------------------------------------------------------------------------------
// File		: v810_fpp.cpp
// Desc		: V810 浮動小数点命令（単精度、IEEE754 の single 形式）
//--------------------------------------------------------------------------------------------------
#include <cmath>
#include <cfloat>
#include <cstring>
#include "v810_inst.h"

// サブオペコード（Format VII の bit31-26。ユーザーズ・マニュアル 付録C (d)）
//   000000 CMPF.S  000010 CVT.WS  000011 CVT.SW  000100 ADDF.S
//   000101 SUBF.S  000110 MULF.S  000111 DIVF.S  001011 TRNC.SW
//
// TKCW は固定値（OTM=0, FIT=1, FZT=1, FVT=1, FUT=0, FPT=0, RDI=0, RD=00）。
//   - 非正規化数、NaN、無限大（指数255）はオペランドにできない → 予約オペランド例外（FRO）
//   - 無効演算（FIV）、ゼロ除算（FZD）、オーバーフロー（FOV）は例外を起こす
//   - アンダーフロー（FUD）、精度低下（FPR）はフラグだけ立てて例外にしない
//   - 丸めは最近接偶数
// 例外では PC は命令自身（復帰PC = 現在のPC）。FRO、FIV、FZD では reg2 も他のフラグも変えない 
//
// 演算は double で行ってから float に丸める。加減乗除は double で計算してから float に丸めても
// 結果が変わらない（二重丸めの問題が起きない）ので、結果は直接 float で計算したのと同じになる。
// 前提: 実行環境の丸めモードが最近接偶数（C++ の既定）。

// サイクル数
// CAUTION: 表5-11 は条件で幅がある（CVT.WS 5-16、CVT.SW 9-14、TRNC.SW 8-14、CMPF.S 7-10、
//          ADDF.S 9-28、SUBF.S 12-28、MULF.S 8-30、DIVF.S 44）。ここでは最小値にしている。
#define	V810_CYCLES_CMPF	(7)
#define	V810_CYCLES_CVTWS	(5)
#define	V810_CYCLES_CVTSW	(9)
#define	V810_CYCLES_ADDF	(9)
#define	V810_CYCLES_SUBF	(12)
#define	V810_CYCLES_MULF	(8)
#define	V810_CYCLES_DIVF	(44)
#define	V810_CYCLES_TRNC	(8)

// オーバーフロー例外のとき、結果に入れる値の指数補正（IEEE754 のトラップ処理の規定、単精度は192）
// CAUTION: マニュアルは「指数を補正した結果が入る」としか書いていない。192 は IEEE754-1985 の値 
#define	V810_FPP_OVF_EXP_ADJUST	(192)

namespace c62emu {
namespace v810 {

static inline float toFloat(u32 v)
{
	float f;
	memcpy(&f, &v, sizeof(f));
	return (f);
}

static inline u32 toBits(float f)
{
	u32 v;
	memcpy(&v, &f, sizeof(v));
	return (v);
}

// 予約オペランド（非正規化数、NaN、無限大）か。ゼロは予約ではない 
static inline bool isReserved(u32 v)
{
	u32 e = (v >> 23) & 0xff;
	return (e == 0xff || (e == 0 && (v & 0x7fffff) != 0));
}

// 予約オペランドの検査。例外を起こしたら true 
static bool checkReserved(Context *c, const Decoded *d, u32 a, u32 b, bool useB)
{
	if (isReserved(a) || (useB && isReserved(b))) {
		c->raiseFloat(V810_PSW_FRO, V810_EXC_CODE_FRO, d->getPc());
		return (true);
	}
	return (false);
}

// 加減乗除。result は double で求めた演算結果 
static void storeArith(Context *c, const Decoded *d, double r)
{
	float f = (float)r;
	u32 bits = toBits(f);

	if (std::isinf(f)) {

		// オーバーフロー。指数を補正した値を reg2 に入れてから例外 
		// CAUTION: 補正の仕方は推測（V810_FPP_OVF_EXP_ADJUST の注記を参照）
		bits = toBits((float)std::ldexp(r, -V810_FPP_OVF_EXP_ADJUST));
		c->setReg(d->getReg2(), bits);
		c->updateFloatFlags(bits);
		c->raiseFloat(V810_PSW_FOV, V810_EXC_CODE_FOV, d->getPc());
		return;
	}
	if (r != 0.0 && std::fabs(f) < FLT_MIN) {

		// アンダーフロー。FUD だけ立てて、結果は0（例外なし）
		c->setFlag(V810_PSW_FUD, true);
		bits = 0;
	}
	else if ((double)f != r) {

		// 精度低下。FPR だけ立てる（例外なし）
		c->setFlag(V810_PSW_FPR, true);
	}
	c->setReg(d->getReg2(), bits);
	c->updateFloatFlags(bits);
}

static void opAddF(Context *c, const Decoded *d)
{
	u32 a = c->getReg(d->getReg2()), b = c->getReg(d->getReg1());
	c->setCyc(V810_CYCLES_ADDF);
	if (checkReserved(c, d, a, b, true)) {
		return;
	}
	storeArith(c, d, (double)toFloat(a) + (double)toFloat(b));
}

static void opSubF(Context *c, const Decoded *d)
{
	u32 a = c->getReg(d->getReg2()), b = c->getReg(d->getReg1());
	c->setCyc(V810_CYCLES_SUBF);
	if (checkReserved(c, d, a, b, true)) {
		return;
	}
	storeArith(c, d, (double)toFloat(a) - (double)toFloat(b));
}

static void opMulF(Context *c, const Decoded *d)
{
	u32 a = c->getReg(d->getReg2()), b = c->getReg(d->getReg1());
	c->setCyc(V810_CYCLES_MULF);
	if (checkReserved(c, d, a, b, true)) {
		return;
	}
	storeArith(c, d, (double)toFloat(a) * (double)toFloat(b));
}

static void opDivF(Context *c, const Decoded *d)
{
	u32 a = c->getReg(d->getReg2()), b = c->getReg(d->getReg1());
	c->setCyc(V810_CYCLES_DIVF);
	if (checkReserved(c, d, a, b, true)) {
		return;
	}
	double fb = (double)toFloat(b);
	if (fb == 0.0) {

		// 0/0 は無効演算、それ以外のゼロ除算は FZD 
		if ((a & 0x7fffffffu) == 0) {
			c->raiseFloat(V810_PSW_FIV, V810_EXC_CODE_FIV, d->getPc());
		}
		else {
			c->raiseFloat(V810_PSW_FZD, V810_EXC_CODE_FZD, d->getPc());
		}
		return;
	}
	storeArith(c, d, (double)toFloat(a) / fb);
}

static void opCmpF(Context *c, const Decoded *d)
{
	u32 a = c->getReg(d->getReg2()), b = c->getReg(d->getReg1());
	c->setCyc(V810_CYCLES_CMPF);
	if (checkReserved(c, d, a, b, true)) {
		return;
	}

	// reg2 - reg1 の符号とゼロだけを見る 
	// CAUTION: 差が正規化数の最小値より小さいとき（アンダーフロー）は、0として扱っている 
	double r = (double)toFloat(a) - (double)toFloat(b);
	if (std::fabs(r) < FLT_MIN) {
		r = 0.0;
	}
	bool neg = (r < 0.0);
	c->setFlag(V810_PSW_CY, neg);
	c->setFlag(V810_PSW_S, neg);
	c->setFlag(V810_PSW_OV, false);
	c->setFlag(V810_PSW_Z, r == 0.0);
}

// 整数 → 浮動小数点
static void opCvtWS(Context *c, const Decoded *d)
{
	s32 v = (s32)c->getReg(d->getReg1());
	float f = (float)v;
	c->setCyc(V810_CYCLES_CVTWS);
	if ((double)f != (double)v) {
		c->setFlag(V810_PSW_FPR, true);
	}
	u32 bits = toBits(f);
	c->setReg(d->getReg2(), bits);
	c->updateFloatFlags(bits);
}

// 浮動小数点 → 整数。round が true なら最近接偶数、false なら0方向への切り捨て 
static void floatToInt(Context *c, const Decoded *d, bool round)
{
	u32 a = c->getReg(d->getReg1());
	if (checkReserved(c, d, a, 0, false)) {
		return;
	}
	double x = (double)toFloat(a);
	double r = round ? std::nearbyint(x) : std::trunc(x);

	// 32bit 整数で表せない範囲は無効演算（reg2 とフラグは変えない）
	if (r >= 2147483648.0 || r < -2147483648.0) {
		c->raiseFloat(V810_PSW_FIV, V810_EXC_CODE_FIV, d->getPc());
		return;
	}
	if (r != x) {
		c->setFlag(V810_PSW_FPR, true);
	}
	s32 v = (s32)r;
	c->setReg(d->getReg2(), (u32)v);

	// CY は変えない 
	c->setFlag(V810_PSW_S, v < 0);
	c->setFlag(V810_PSW_OV, false);
	c->setFlag(V810_PSW_Z, v == 0);
}

static void opCvtSW(Context *c, const Decoded *d)
{
	c->setCyc(V810_CYCLES_CVTSW);
	floatToInt(c, d, true);
}

static void opTrncSW(Context *c, const Decoded *d)
{
	c->setCyc(V810_CYCLES_TRNC);
	floatToInt(c, d, false);
}

// CAUTION: XB(001000)、XH(001001)、REV(001010)、MPYHW(001100) は手元のマニュアルに無い。
//          コミュニティの資料にある拡張命令なので、ここでは不正命令コードにしている 
static void opFppIllegal(Context *c, const Decoded *d)
{
	c->raise(V810_EXC_CODE_ILLEGAL, V810_EXC_ADDR_ILLEGAL, d->getPc());
}

// サブオペコード 0-15 の表。16以上はすべて不正 
static const Handler sFppTable[16] = {
	opCmpF,       opFppIllegal, opCvtWS,      opCvtSW,
	opAddF,       opSubF,       opMulF,       opDivF,
	opFppIllegal, opFppIllegal, opFppIllegal, opTrncSW,
	opFppIllegal, opFppIllegal, opFppIllegal, opFppIllegal,
};

//--------------------------------------------------------------------------------------------------
// FppHandler
// Desc		: 浮動小数点命令 
// Param	: コンテキスト 
//			: デコード結果（sub がサブオペコード）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void FppHandler(Context *c, const Decoded *d)
{
	Handler h = (d->getSub() < 16) ? sFppTable[d->getSub()] : opFppIllegal;
	h(c, d);
}

}	// v810
}	// c62emu
