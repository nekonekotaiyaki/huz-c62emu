//--------------------------------------------------------------------------------------------------
// File		: test_v810.cpp
// Desc		: V810 の単体テスト（ユーザーズ・マニュアルの仕様から書いた期待値）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include <vector>
#include "interface/icpu.h"
#include "emu/v810/v810_core.h"

using namespace c62emu;

// テスト用のバス。平らなRAM。範囲外はミラーされる 
class FlatBus : public IBus {
public:
	explicit FlatBus(u32 size) : mMask(size - 1), mMem(size, 0) { }
	u8 read8(u32 a) override { return mMem[a & mMask]; }
	u16 read16(u32 a) override { return (u16)(read8(a) | (read8(a + 1) << 8)); }
	u32 read32(u32 a) override { return read16(a) | ((u32)read16(a + 2) << 16); }
	void write8(u32 a, u8 v) override { mMem[a & mMask] = v; }
	void write16(u32 a, u16 v) override { write8(a, (u8)v); write8(a + 1, (u8)(v >> 8)); }
	void write32(u32 a, u32 v) override { write16(a, (u16)v); write16(a + 2, (u16)(v >> 16)); }
	u8 in8(u32 a) override { return read8(a); }
	u16 in16(u32 a) override { return read16(a); }
	u32 in32(u32 a) override { return read32(a); }
	void out8(u32 a, u8 v) override { write8(a, v); }
	void out16(u32 a, u16 v) override { write16(a, v); }
	void out32(u32 a, u32 v) override { write32(a, v); }
	u32 waitCycles() override { u32 w = pending; pending = 0; return w; }
	u32 pending = 0;
private:
	u32 mMask;
	std::vector<u8> mMem;
};

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// ---- ミニアセンブラ（命令を16bit語の列にする） ----
typedef std::vector<u16> Code;
static void f1(Code &c, int op, int reg1, int reg2)      { c.push_back((u16)(op << 10 | reg2 << 5 | reg1)); }
static void f2(Code &c, int op, int imm5, int reg2)      { c.push_back((u16)(op << 10 | reg2 << 5 | (imm5 & 31))); }
static void f3(Code &c, int cond, int disp9)             { c.push_back((u16)(0x4 << 13 | cond << 9 | (disp9 & 0x1FF))); }
static void f56(Code &c, int op, int reg1, int reg2, int imm16) {
	c.push_back((u16)(op << 10 | reg2 << 5 | reg1)); c.push_back((u16)imm16);
}
static void f4(Code &c, int op, int disp26) {
	c.push_back((u16)(op << 10 | ((disp26 >> 16) & 0x3FF))); c.push_back((u16)disp26);
}

enum { MOV = 0x00, ADD, SUB, CMP, SHL, SHR, JMP, SAR, MUL, DIV, MULU, DIVU, OR, AND, XOR, NOT };
enum { MOVI = 0x10, ADDI5, SETF, CMPI, SHLI, SHRI, SARI = 0x17, TRAP = 0x18, RETI, HALT, LDSR = 0x1C, STSR };
enum { MOVEA = 0x28, ADDI, JR, JAL, ORI, ANDI, XORI, MOVHI };
enum { LDB = 0x30, LDH, LDW = 0x33, STB, STH, STW = 0x37 };
enum { COND_V, COND_C, COND_Z, COND_NH, COND_N, COND_T, COND_LT, COND_LE,
       COND_NV, COND_NC, COND_NZ, COND_H, COND_P, COND_F, COND_GE, COND_GT };

struct Machine {
	FlatBus bus;
	v810::Core cpu;
	v810::Context &c;
	// リセット直後は PSW.NP=1（例外が致命的になる）。実機ではブートコードが PSW を初期化するので、
	// テストでは最初から PSW=0 にしておく
	Machine() : bus(1u << 20), cpu(&bus), c(*cpu.context()) { cpu.reset(); c.setPc(0x1000); c.setPsw(0); }
	void load(const Code &code, u32 addr = 0x1000) {
		for (size_t i = 0; i < code.size(); i++) bus.write16(addr + (u32)i * 2, code[i]);
		c.setPc(addr);
	}
	void run(int n) { for (int i = 0; i < n; i++) cpu.step(); }
};

static bool Z(v810::Context &c)  { return c.isFlag(V810_PSW_Z); }
static bool S(v810::Context &c)  { return c.isFlag(V810_PSW_S); }
static bool OV(v810::Context &c) { return c.isFlag(V810_PSW_OV); }
static bool CY(v810::Context &c) { return c.isFlag(V810_PSW_CY); }

static void testReset()
{
	puts("reset");
	Machine m;
	m.cpu.reset();
	CHECK_EQ(m.c.getPc(), 0xFFFFFFF0);
	CHECK_EQ(m.c.getPsw(), 0x00008000);
	CHECK_EQ(m.c.getSreg(V810_SR_ECR), 0x0000FFF0);
	CHECK_EQ(m.c.getSreg(V810_SR_PIR), 0x00008100);
}

static void testMovAdd()
{
	puts("mov/add/sub/cmp flags");
	Machine m; Code c;
	f2(c, MOVI, 5, 1);			// r1 = 5
	f2(c, MOVI, -1, 2);			// r2 = -1
	f1(c, ADD, 1, 2);			// r2 = r2 + r1 = 4 (CY=1)
	m.load(c); m.run(3);
	CHECK_EQ(m.c.getReg(1), 5);
	CHECK_EQ(m.c.getReg(2), 4);
	CHECK(CY(m.c)); CHECK(!OV(m.c)); CHECK(!S(m.c)); CHECK(!Z(m.c));

	// 符号付きオーバーフロー: 0x7FFFFFFF + 1
	Machine m2; Code c2;
	f56(c2, MOVHI, 0, 1, 0x7FFF);		// r1 = 0x7FFF0000
	f56(c2, ORI, 1, 1, 0xFFFF);			// r1 = 0x7FFFFFFF
	f2(c2, ADDI5, 1, 1);				// r1 += 1
	m2.load(c2); m2.run(3);
	CHECK_EQ(m2.c.getReg(1), 0x80000000);
	CHECK(OV(m2.c)); CHECK(S(m2.c)); CHECK(!CY(m2.c));

	// SUB の借り: 0 - 1
	Machine m4; Code c4;
	f2(c4, MOVI, 1, 1);
	f2(c4, MOVI, 0, 2);
	f1(c4, SUB, 1, 2);					// r2 = 0 - 1
	m4.load(c4); m4.run(3);
	CHECK_EQ(m4.c.getReg(2), 0xFFFFFFFF);
	CHECK(CY(m4.c)); CHECK(S(m4.c)); CHECK(!Z(m4.c)); CHECK(!OV(m4.c));

	// CMP は書き込まない
	Machine m5; Code c5;
	f2(c5, MOVI, 7, 1);
	f2(c5, CMPI, 7, 1);
	m5.load(c5); m5.run(2);
	CHECK_EQ(m5.c.getReg(1), 7);
	CHECK(Z(m5.c)); CHECK(!CY(m5.c));
}

static void testR0()
{
	puts("r0 は常に0");
	Machine m; Code c;
	f2(c, MOVI, 9, 0);
	f56(c, MOVEA, 0, 0, 0x1234);
	f1(c, ADD, 0, 0);
	m.load(c); m.run(3);
	CHECK_EQ(m.c.getReg(0), 0);
}

static void testLogicShift()
{
	puts("logic / shift");
	Machine m; Code c;
	f2(c, MOVI, -1, 1);			// r1 = FFFFFFFF
	f2(c, SHLI, 1, 1);			// r1 = FFFFFFFE, CY=1
	m.load(c); m.run(2);
	CHECK_EQ(m.c.getReg(1), 0xFFFFFFFE);
	CHECK(CY(m.c)); CHECK(S(m.c)); CHECK(!OV(m.c));

	Machine m2; Code c2;
	f2(c2, MOVI, -8, 1);		// r1 = FFFFFFF8
	f2(c2, SARI, 2, 1);			// 算術右 → FFFFFFFE
	f2(c2, SHRI, 0, 1);			// シフト数0: 値もCYも変化なし(CY=0)
	m2.load(c2); m2.run(3);
	CHECK_EQ(m2.c.getReg(1), 0xFFFFFFFE);
	CHECK(!CY(m2.c));

	Machine m3; Code c3;
	f2(c3, MOVI, 12, 1);
	f2(c3, MOVI, 10, 2);
	f1(c3, XOR, 1, 2);			// 10 ^ 12 = 6   （旧コードで登録漏れだった命令）
	f1(c3, OR,  1, 2);			// 6 | 12 = 14
	f1(c3, AND, 1, 2);			// 14 & 12 = 12
	f1(c3, NOT, 2, 3);			// r3 = ~r2
	m3.load(c3); m3.run(6);
	CHECK_EQ(m3.c.getReg(2), 12);
	CHECK_EQ(m3.c.getReg(3), 0xFFFFFFF3);
	// 論理演算は CY を変えない
	Machine m4; Code c4;
	f2(c4, MOVI, -1, 1);
	f2(c4, ADDI5, 1, 1);		// CY=1
	f1(c4, OR, 1, 1);
	m4.load(c4); m4.run(3);
	CHECK(CY(m4.c)); CHECK(Z(m4.c));
}

static void testImm()
{
	puts("16bit imm");
	Machine m; Code c;
	f56(c, MOVHI, 0, 1, 0x1234);		// r1 = 12340000
	f56(c, MOVEA, 1, 1, 0x5678);		// r1 = 12345678
	f56(c, MOVEA, 1, 2, 0xFFFF);		// r2 = r1 - 1
	f56(c, ANDI, 1, 3, 0xF0F0);			// r3 = 5670
	f56(c, XORI, 3, 4, 0x00FF);			// r4 = 5670 ^ 00FF = 5689
	m.load(c); m.run(5);
	CHECK_EQ(m.c.getReg(1), 0x12345678);
	CHECK_EQ(m.c.getReg(2), 0x12345677);
	CHECK_EQ(m.c.getReg(3), 0x00005070);
	CHECK_EQ(m.c.getReg(4), 0x0000508F);
}

static void testBranch()
{
	puts("branch");
	// BNZ ループで 1+2+...+10
	Machine m; Code c;
	f2(c, MOVI, 10, 1);			// 1000: r1 = 10
	f2(c, MOVI, 0, 2);			// 1002: r2 = 0
	f1(c, ADD, 1, 2);			// 1004: r2 += r1
	f2(c, ADDI5, -1, 1);		// 1006: r1 -= 1 (Zを設定)
	f3(c, COND_NZ, -4);			// 1008: BNZ 1004
	m.load(c);
	for (int i = 0; i < 200 && m.c.getPc() != 0x100A; i++) m.cpu.step();
	CHECK_EQ(m.c.getReg(2), 55);
	CHECK_EQ(m.c.getReg(1), 0);

	// 条件分岐のサイクル：成立3 / 不成立1
	Machine m2; Code c2;
	f2(c2, CMPI, 0, 0);			// Z=1
	f3(c2, COND_Z, 8);			// 成立
	m2.load(c2); m2.cpu.step();
	CHECK_EQ(m2.cpu.step(), 3);
	CHECK_EQ(m2.c.getPc(), 0x1002 + 8);

	Machine m3; Code c3;
	f2(c3, CMPI, 0, 0);
	f3(c3, COND_NZ, 8);			// 不成立
	m3.load(c3); m3.cpu.step();
	CHECK_EQ(m3.cpu.step(), 1);
	CHECK_EQ(m3.c.getPc(), 0x1004);

	// JAL / JMP / JR
	Machine m4; Code c4;
	f4(c4, JAL, 0x10);			// 1000: JAL 1010 -> r31 = 1004
	m4.load(c4);
	CHECK_EQ(m4.cpu.step(), 3);
	CHECK_EQ(m4.c.getPc(), 0x1010);
	CHECK_EQ(m4.c.getReg(31), 0x1004);
	Code c5; f1(c5, JMP, 31, 0);
	m4.load(c5, 0x1010);
	m4.cpu.step();
	CHECK_EQ(m4.c.getPc(), 0x1004);
	Machine m6; Code c6;
	f4(c6, JR, -4);				// 1000: JR 0FFC
	m6.load(c6); m6.cpu.step();
	CHECK_EQ(m6.c.getPc(), 0x0FFC);

	// 符号付き比較: -1 < 1
	Machine m7; Code c7;
	f2(c7, MOVI, -1, 1);
	f2(c7, CMPI, 1, 1);
	f2(c7, SETF, COND_LT, 2);
	f2(c7, SETF, COND_H, 3);	// 符号なしでは 0xFFFFFFFF > 1 → H
	f2(c7, SETF, COND_F, 4);
	f2(c7, SETF, COND_T, 5);
	m7.load(c7); m7.run(6);
	CHECK_EQ(m7.c.getReg(2), 1);
	CHECK_EQ(m7.c.getReg(3), 1);
	CHECK_EQ(m7.c.getReg(4), 0);
	CHECK_EQ(m7.c.getReg(5), 1);
}

static void testMem()
{
	puts("load/store");
	Machine m; Code c;
	f56(c, MOVHI, 0, 1, 0x0001);			// r1 = 0x00010000
	f56(c, MOVEA, 0, 2, 0x80FF);			// r2 = 0xFFFF80FF（符号拡張）
	f56(c, STW, 1, 2, 0x0010);				// [r1+0x10] = r2
	f56(c, LDB, 1, 3, 0x0010);				// 0xFF → FFFFFFFF
	f56(c, LDH, 1, 4, 0x0010);				// 0x80FF → FFFF80FF
	f56(c, LDW, 1, 5, 0x0012);				// 下位2bitが0にマスク → [0x10] を読む
	f56(c, LDH, 1, 6, 0x0011);				// bit0 マスク
	f56(c, STB, 1, 0, 0x0020);				// [r1+0x20] = 0
	m.load(c); m.run(8);
	CHECK_EQ(m.bus.read32(0x10010), 0xFFFF80FF);
	CHECK_EQ(m.c.getReg(3), 0xFFFFFFFF);
	CHECK_EQ(m.c.getReg(4), 0xFFFF80FF);
	CHECK_EQ(m.c.getReg(5), 0xFFFF80FF);
	CHECK_EQ(m.c.getReg(6), 0xFFFF80FF);
}

static void testMulDiv()
{
	puts("mul/div");
	Machine m; Code c;
	f56(c, MOVHI, 0, 1, 0x4000);			// r1 = 0x40000000
	f2(c, MOVI, 4, 2);						// r2 = 4
	f1(c, MUL, 1, 2);						// r2 = lo = 0, r30 = hi = 1, OV=1
	m.load(c); m.run(3);
	CHECK_EQ(m.c.getReg(2), 0);
	CHECK_EQ(m.c.getReg(30), 1);
	CHECK(OV(m.c)); CHECK(Z(m.c));

	Machine m2; Code c2;
	f2(c2, MOVI, -7, 1);
	f2(c2, MOVI, 2, 2);
	f1(c2, DIV, 2, 1);						// r1 = -7 / 2 = -3, r30 = -1
	m2.load(c2); m2.run(3);
	CHECK_EQ(m2.c.getReg(1), 0xFFFFFFFD);
	CHECK_EQ(m2.c.getReg(30), 0xFFFFFFFF);
	CHECK(S(m2.c));

	// 0x80000000 / -1
	Machine m3; Code c3;
	f56(c3, MOVHI, 0, 1, 0x8000);
	f2(c3, MOVI, -1, 2);
	f1(c3, DIV, 2, 1);
	m3.load(c3); m3.run(3);
	CHECK_EQ(m3.c.getReg(1), 0x80000000);
	CHECK_EQ(m3.c.getReg(30), 0);
	CHECK(OV(m3.c));

	// ゼロ除算 → 例外 FF80、ハンドラ FFFFFF80、復帰PCは命令自身
	Machine m4; Code c4;
	f2(c4, MOVI, 5, 1);
	f1(c4, DIV, 0, 1);						// r1 / r0(=0)
	m4.load(c4); m4.run(2);
	CHECK_EQ(m4.c.getPc(), 0xFFFFFF80);
	CHECK_EQ(m4.c.getSreg(V810_SR_EIPC), 0x1002);
	CHECK_EQ(m4.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFF80);
	CHECK_EQ(m4.c.getReg(1), 5);
	CHECK(m4.c.isFlag(V810_PSW_EP)); CHECK(m4.c.isFlag(V810_PSW_ID));
}

static void testTrapReti()
{
	puts("trap / reti / ldsr / stsr");
	Machine m; Code c;
	f2(c, TRAP, 0x03, 0);					// TRAP 3 → FFFFFFA0, code FFA3
	m.load(c); CHECK_EQ(m.cpu.step(), 15);
	CHECK_EQ(m.c.getPc(), 0xFFFFFFA0);
	CHECK_EQ(m.c.getSreg(V810_SR_EIPC), 0x1002);
	CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFFA3);
	CHECK(m.c.isFlag(V810_PSW_EP));

	Code r; f2(r, RETI, 0, 0);
	m.load(r, 0x2000);
	m.c.setPc(0x2000);
	CHECK_EQ(m.cpu.step(), 10);
	CHECK_EQ(m.c.getPc(), 0x1002);
	CHECK(!m.c.isFlag(V810_PSW_EP));

	Machine m2; Code c2;
	f2(c2, TRAP, 0x15, 0);					// 0x1n → FFFFFFB0, code FFB5
	m2.load(c2); m2.cpu.step();
	CHECK_EQ(m2.c.getPc(), 0xFFFFFFB0);
	CHECK_EQ(m2.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFFB5);

	// 二重例外（EP=1で再度TRAP）→ FEPC, NMIハンドラ
	Code c3; f2(c3, TRAP, 0, 0);
	m2.load(c3, 0x3000);
	m2.cpu.step();
	CHECK_EQ(m2.c.getPc(), 0xFFFFFFD0);
	CHECK_EQ(m2.c.getSreg(V810_SR_FEPC), 0x3002);
	CHECK(m2.c.isFlag(V810_PSW_NP));

	// LDSR / STSR
	Machine m3; Code c3b;
	f56(c3b, MOVEA, 0, 1, 0xFFFF);			// r1 = FFFFFFFF
	f2(c3b, LDSR, V810_SR_PSW, 1);				// PSW <- r1（書き込めるビットだけ）
	f2(c3b, STSR, V810_SR_PSW, 2);				// r2 <- PSW
	f2(c3b, STSR, V810_SR_PIR, 3);
	f2(c3b, LDSR, V810_SR_PIR, 1);				// 読み出し専用：無視
	f2(c3b, STSR, V810_SR_PIR, 4);
	m3.load(c3b); m3.run(6);
	CHECK_EQ(m3.c.getReg(2), 0x000FF3FF);
	CHECK_EQ(m3.c.getReg(3), 0x8100);
	CHECK_EQ(m3.c.getReg(4), 0x8100);
}

static void testIllegal()
{
	puts("illegal opcode / HALT");
	Machine m; Code c;
	c.push_back((u16)(0x16 << 10));			// 予約 (010110)
	m.load(c); m.cpu.step();
	CHECK_EQ(m.c.getPc(), 0xFFFFFF90);
	CHECK_EQ(m.c.getSreg(V810_SR_EIPC), 0x1000);

	Machine m2; Code c2;
	f2(c2, HALT, 0, 0);
	m2.load(c2); m2.cpu.step();
	CHECK(m2.c.isHalted());
}

static void testNoLeak()
{
	puts("前の命令の値が残らない（旧コードの問題の回帰テスト）");
	// 16bit命令の直後に32bit命令。decode が毎回作り直すので
	// 前の命令の imm16/disp/cond が次に影響しない。
	Machine m; Code c;
	f56(c, MOVEA, 0, 1, 0x1234);	// imm16 = 0x1234
	f1(c, MOV, 1, 2);				// 16bit。imm16は0のはず
	f3(c, COND_F, 0x40);			// 不成立（NOP相当）
	f2(c, MOVI, 3, 3);
	m.load(c); m.run(4);
	CHECK_EQ(m.c.getReg(1), 0x1234);
	CHECK_EQ(m.c.getReg(2), 0x1234);
	CHECK_EQ(m.c.getReg(3), 3);
	CHECK_EQ(m.c.getPc(), 0x1000 + 4 + 2 + 2 + 2);

	// MOVEA/ORI など 1xxxxx の 32bit命令が Bcond と誤認されない
	Machine m2; Code c2;
	f56(c2, MOVEA, 0, 1, 0x00AA);
	f56(c2, ORI, 1, 2, 0x5500);
	m2.load(c2); m2.run(2);
	CHECK_EQ(m2.c.getReg(2), 0x55AA);
}

static void testClock()
{
	puts("onClock: 余りサイクルの持ち越し");
	Machine m; Code c;
	f1(c, MUL, 1, 2);					// 13サイクル
	f2(c, MOVI, 1, 3);					// 1サイクル
	m.load(c);
	m.c.setReg(1, 2); m.c.setReg(2, 3);

	m.cpu.onClock(10);					// MUL を実行（3サイクル使いすぎ）
	CHECK_EQ(m.c.getReg(2), 6);
	CHECK_EQ(m.c.getReg(3), 0);
	CHECK_EQ(m.cpu.cycles(), 13);

	m.cpu.onClock(3);					// 借りの返済で消える。次の命令は動かない
	CHECK_EQ(m.c.getReg(3), 0);
	m.cpu.onClock(1);					// ここで MOV
	CHECK_EQ(m.c.getReg(3), 1);
	CHECK_EQ(m.cpu.cycles(), 14);
}

static void testInterrupt()
{
	puts("INT / NMI / HALT");
	v810::Context *k;

	// HALT から INT レベル5 で起きる 
	{
		Machine m; Code c; k = &m.c;
		f2(c, HALT, 0, 0);
		m.load(c); m.cpu.step();
		CHECK(k->isHalted());
		m.cpu.onClock(100);				// 待つだけ
		CHECK(k->isHalted());
		CHECK_EQ(k->getPc(), 0x1002);

		ICpu *p = &m.cpu;				// ICpu 経由でも使える
		p->setInt(true, 5);
		m.cpu.step();
		CHECK(!k->isHalted());
		CHECK_EQ(k->getPc(), 0xFFFFFE50);
		CHECK_EQ(k->getSreg(V810_SR_EIPC), 0x1002);
		CHECK_EQ(k->getSreg(V810_SR_ECR) & 0xFFFF, 0xFE50);
		CHECK(k->isFlag(V810_PSW_EP)); CHECK(k->isFlag(V810_PSW_ID));
		CHECK_EQ((k->getPsw() >> 16) & 0xF, 6);		// I = n+1

		p->setInt(false, 0);
		Code r; f2(r, RETI, 0, 0);
		m.load(r, 0xFFFFFE50);			// ミラーされたRAMにハンドラを置く
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0x1002);
		CHECK(!k->isFlag(V810_PSW_EP));
	}

	// マスク： ID、EP、NP、レベル 
	{
		Machine m; Code c; k = &m.c;
		for (int i = 0; i < 8; i++) f1(c, MOV, 0, 0);
		m.load(c);
		k->setPsw(V810_PSW_ID);
		m.cpu.setInt(true, 15);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0x1002);		// ID=1 では受け付けない

		k->setPsw(V810_PSW_EP);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0x1004);

		k->setPsw(8u << 16);	// I=8
		m.cpu.setInt(true, 7);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0x1006);		// レベル7 < 8 は受け付けない

		m.cpu.setInt(true, 8);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0xFFFFFE80);	// レベル8 は受け付ける

		// 最高レベル15は I=15 でも受け付ける。I は15のまま 
		Machine m2; k = &m2.c;
		k->setPsw(15u << 16);
		m2.cpu.setInt(true, 15);
		m2.cpu.step();
		CHECK_EQ(k->getPc(), 0xFFFFFEF0);
		CHECK_EQ((k->getPsw() >> 16) & 0xF, 15);
	}

	// NMI。NP=1 の間は要求を保持して、NP=0 になってから受け付ける 
	{
		Machine m; Code c; k = &m.c;
		for (int i = 0; i < 4; i++) f1(c, MOV, 0, 0);
		m.load(c);
		m.cpu.setNmi(true);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0xFFFFFFD0);
		CHECK_EQ(k->getSreg(V810_SR_FEPC), 0x1000);
		CHECK_EQ(k->getSreg(V810_SR_ECR) >> 16, 0xFFD0);
		CHECK(k->isFlag(V810_PSW_NP)); CHECK(k->isFlag(V810_PSW_ID));

		// NMI処理中の2回目 
		k->setPc(0x1000);
		m.cpu.setNmi(false);
		m.cpu.setNmi(true);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0x1002);		// まだ受け付けない
		k->setPsw(k->getPsw() & ~V810_PSW_NP);	// RETI/LDSR で NP=0 にしたのと同じ 
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0xFFFFFFD0);
		CHECK_EQ(k->getSreg(V810_SR_FEPC), 0x1002);

		// 変化が無ければ繰り返し受け付けない 
		k->setPsw(0); k->setPc(0x1000);
		m.cpu.step();
		CHECK_EQ(k->getPc(), 0x1002);
	}
}

// ---- ビットストリング命令 ----
enum { SCH0BSU = 0x00, SCH0BSD, SCH1BSU, SCH1BSD,
       ORBSU = 0x08, ANDBSU, XORBSU, MOVBSU, ORNBSU, ANDNBSU, XORNBSU, NOTBSU };

static u32 gSeed = 12345;
static u32 rnd() { gSeed = gSeed * 1664525u + 1013904223u; return gSeed >> 8; }

// メモリ上のビット（bit index = ワードアドレス*8 + ワード内オフセット）
static int getBit(FlatBus &b, u32 pos) { return (b.read8(pos >> 3) >> (pos & 7)) & 1; }
static void setBit(FlatBus &b, u32 pos, int v) {
	u8 x = b.read8(pos >> 3);
	x = (u8)((x & ~(1u << (pos & 7))) | ((u32)v << (pos & 7)));
	b.write8(pos >> 3, x);
}
static int logicBit(int sub, int d, int s) {
	if (sub & 4) s ^= 1;
	switch (sub & 3) { case 0: return d | s; case 1: return d & s; case 2: return d ^ s; default: return s; }
}

// BSTR 命令1つを、PCが次へ進むまで実行する。実行回数（ワードごとの呼び出し数）を返す 
static int runBstr(Machine &m, int sub, int maxSteps = 100000)
{
	Code c; f2(c, 0x1F, sub, 0);
	m.load(c);
	int n = 0;
	while (m.c.getPc() == 0x1000 && n < maxSteps) { m.cpu.step(); n++; }
	return n;
}

static void testBstrArith()
{
	puts("bit string: 転送・論理演算（ビット単位の参照実装と比較）");
	const u32 SRC = 0x2000, DST = 0x4000;
	int bad = 0;
	for (int sub = ORBSU; sub <= NOTBSU; sub++) {
		for (int trial = 0; trial < 300; trial++) {
			Machine m;
			u32 srcOfs = rnd() % 32, dstOfs = rnd() % 32;
			u32 len = (trial < 4) ? (u32)trial : (rnd() % 200);
			for (u32 i = 0; i < 128; i++) { m.bus.write8(SRC + i, (u8)rnd()); m.bus.write8(DST + i, (u8)rnd()); }

			// 期待値（参照実装）
			Machine ref;
			for (u32 i = 0; i < 128; i++) { ref.bus.write8(SRC + i, m.bus.read8(SRC + i)); ref.bus.write8(DST + i, m.bus.read8(DST + i)); }
			u32 sp = SRC * 8 + srcOfs, dp = DST * 8 + dstOfs;
			for (u32 i = 0; i < len; i++) setBit(ref.bus, dp + i, logicBit(sub, getBit(ref.bus, dp + i), getBit(ref.bus, sp + i)));

			m.c.setReg(26, dstOfs); m.c.setReg(27, srcOfs); m.c.setReg(28, len); m.c.setReg(29, DST); m.c.setReg(30, SRC);
			runBstr(m, sub);

			bool ok = true;
			for (u32 i = 0; i < 128; i++) {
				if (m.bus.read8(DST + i) != ref.bus.read8(DST + i)) ok = false;
				if (m.bus.read8(SRC + i) != ref.bus.read8(SRC + i)) ok = false;
			}
			u32 sEnd = sp + len, dEnd = dp + len;
			if (m.c.getReg(30) != (sEnd >> 5) * 4 || m.c.getReg(27) != (sEnd & 31)) ok = false;
			if (m.c.getReg(29) != (dEnd >> 5) * 4 || m.c.getReg(26) != (dEnd & 31)) ok = false;
			if (m.c.getReg(28) != 0) ok = false;
			if (m.c.getPc() != 0x1002) ok = false;
			if (!ok) { if (bad < 5) printf("  sub=%02X trial=%d srcOfs=%u dstOfs=%u len=%u\n", sub, trial, srcOfs, dstOfs, len); bad++; }
		}
	}
	CHECK_EQ(bad, 0);

	// 1ワードごとに命令へ戻る（96bit = 3ワード → 3回）
	Machine m;
	for (u32 i = 0; i < 12; i++) m.bus.write8(SRC + i, (u8)(0x11 * (i + 1)));
	m.c.setReg(26, 0); m.c.setReg(27, 0); m.c.setReg(28, 96); m.c.setReg(29, DST); m.c.setReg(30, SRC);
	CHECK_EQ(runBstr(m, MOVBSU), 3);
	CHECK_EQ(m.bus.read32(DST), 0x44332211);
	CHECK_EQ(m.bus.read32(DST + 8), 0xCCBBAA99);
	CHECK_EQ(m.c.getReg(29), DST + 12);

	// サイクル：ビット長0は14、1ワードは 26+6 
	Machine m0;
	m0.c.setReg(28, 0);
	{ Code c; f2(c, 0x1F, MOVBSU, 0); m0.load(c); }
	CHECK_EQ(m0.cpu.step(), 14);
	Machine m1;
	m1.c.setReg(28, 32); m1.c.setReg(29, DST); m1.c.setReg(30, SRC);
	{ Code c; f2(c, 0x1F, MOVBSU, 0); m1.load(c); }
	CHECK_EQ(m1.cpu.step(), 32);
}

static void testBstrSearch()
{
	puts("bit string: 検索（ビット単位の参照実装と比較）");
	const u32 BASE = 0x3000;
	int bad = 0;
	for (int sub = SCH0BSU; sub <= SCH1BSD; sub++) {
		u32 target = (sub >> 1) & 1;
		bool up = (sub & 1) == 0;
		for (int trial = 0; trial < 400; trial++) {
			Machine m;
			u32 ofs = rnd() % 32;
			u32 len = (trial < 3) ? (u32)trial : (rnd() % 200);
			u32 density = rnd() % 4;		// ビットが立つ密度を変える 
			for (u32 i = 0; i < 128; i++) {
				u8 b = (u8)rnd();
				if (density == 0) b = target ? 0 : 0xFF;			// 見つからない確率を上げる 
				if (density == 1) b = (u8)(target ? (rnd() % 64 == 0 ? 0x10 : 0) : (rnd() % 64 == 0 ? 0xEF : 0xFF));
				m.bus.write8(BASE + i, b);
			}
			u32 skip0 = rnd() % 1000;
			u32 startPos = (BASE + 64) * 8 + ofs;		// 真ん中から始める（下方向にも余裕を持たせる）

			// 期待値 
			u32 skipped = 0; bool found = false;
			for (u32 i = 0; i < len; i++) {
				int bit = getBit(m.bus, up ? startPos + i : startPos - i);
				if ((u32)bit == target) { found = true; break; }
				skipped++;
			}
			u32 expR28 = found ? len - skipped - 1 : 0;
			u32 consumed = found ? skipped + 1 : len;
			u32 endPos = up ? startPos + consumed : startPos - consumed;

			m.c.setReg(27, ofs); m.c.setReg(28, len); m.c.setReg(29, skip0); m.c.setReg(30, BASE + 64);
			runBstr(m, sub);

			bool ok = true;
			if (len == 0) {
				ok = m.c.isFlag(V810_PSW_Z) && m.c.getReg(28) == 0 && m.c.getReg(29) == skip0 && m.c.getReg(27) == ofs && m.c.getReg(30) == BASE + 64;
			} else {
				if (m.c.isFlag(V810_PSW_Z) == found) ok = false;
				if (m.c.getReg(29) != skip0 + (found ? skipped : len)) ok = false;
				if (m.c.getReg(28) != expR28) ok = false;
				if (m.c.getReg(30) != (endPos >> 5) * 4 || m.c.getReg(27) != (endPos & 31)) ok = false;
			}
			if (m.c.getPc() != 0x1002) ok = false;
			if (!ok) { if (bad < 5) printf("  sub=%02X trial=%d ofs=%u len=%u found=%d skipped=%u\n", sub, trial, ofs, len, found, skipped); bad++; }
		}
	}
	CHECK_EQ(bad, 0);

	// サイクル：ビット長0 は上方向13、下方向15 
	Machine mu; { Code c; f2(c, 0x1F, SCH0BSU, 0); mu.load(c); }
	mu.c.setReg(28, 0);
	CHECK_EQ(mu.cpu.step(), 13);
	Machine md; { Code c; f2(c, 0x1F, SCH1BSD, 0); md.load(c); }
	md.c.setReg(28, 0);
	CHECK_EQ(md.cpu.step(), 15);
}

static void testBstrInterrupt()
{
	puts("bit string: 途中で割り込み → RETI で同じ命令から再開");
	const u32 SRC = 0x2000, DST = 0x4000;
	Machine m;
	for (u32 i = 0; i < 12; i++) m.bus.write8(SRC + i, (u8)(0x11 * (i + 1)));
	m.c.setReg(26, 0); m.c.setReg(27, 0); m.c.setReg(28, 96); m.c.setReg(29, DST); m.c.setReg(30, SRC);
	Code c; f2(c, 0x1F, MOVBSU, 0);
	m.load(c);
	Code r; f2(r, RETI, 0, 0);
	m.load(r, 0xFFFFFE30);					// INT レベル3のハンドラ（ミラーされたRAM）
	m.c.setPc(0x1000);

	m.cpu.step();							// 1ワード目
	CHECK_EQ(m.c.getPc(), 0x1000);
	CHECK_EQ(m.bus.read32(DST), 0x44332211);
	CHECK_EQ(m.bus.read32(DST + 4), 0);

	m.cpu.setInt(true, 3);
	m.cpu.step();							// 割り込みを受け付ける
	CHECK_EQ(m.c.getPc(), 0xFFFFFE30);
	CHECK_EQ(m.c.getSreg(V810_SR_EIPC), 0x1000);	// 復帰PCは命令自身 
	m.cpu.setInt(false, 0);

	m.cpu.step();							// RETI
	CHECK_EQ(m.c.getPc(), 0x1000);
	for (int i = 0; i < 5 && m.c.getPc() == 0x1000; i++) m.cpu.step();
	CHECK_EQ(m.c.getPc(), 0x1002);
	CHECK_EQ(m.bus.read32(DST + 4), 0x88776655);
	CHECK_EQ(m.bus.read32(DST + 8), 0xCCBBAA99);
}

static void testBstrIllegal()
{
	puts("bit string: 予約のサブオペコード");
	Machine m; Code c;
	f2(c, 0x1F, 0x04, 0);
	m.load(c); m.cpu.step();
	CHECK_EQ(m.c.getPc(), 0xFFFFFF90);
	CHECK_EQ(m.c.getSreg(V810_SR_EIPC), 0x1000);
}

// ---- 浮動小数点命令 ----
#include <string.h>
#include <math.h>
#include <float.h>
enum { CMPF = 0x00, CVTWS = 0x02, CVTSW, ADDF, SUBF, MULF, DIVF, TRNCSW = 0x0B };

static u32 fb(float f) { u32 v; memcpy(&v, &f, 4); return v; }
static float bf(u32 v) { float f; memcpy(&f, &v, 4); return f; }

// 1命令だけ実行する。r1 = reg1 の値、r2 = reg2 の値 
static void runFpp(Machine &m, int sub, u32 r1, u32 r2)
{
	Code c; c.push_back((u16)(0x3E << 10 | 2 << 5 | 1)); c.push_back((u16)(sub << 10));
	m.load(c);
	m.c.setReg(1, r1); m.c.setReg(2, r2);
	m.cpu.step();
}
static bool fl(Machine &m, u32 f) { return m.c.isFlag(f); }

static void testFppBasic()
{
	puts("fpp: 基本（加減乗除、フラグ）");
	{ Machine m; runFpp(m, ADDF, fb(1.5f), fb(2.25f));
	  CHECK_EQ(m.c.getReg(2), fb(3.75f)); CHECK(!fl(m, V810_PSW_Z)); CHECK(!fl(m, V810_PSW_S)); CHECK(!fl(m, V810_PSW_CY));
	  CHECK_EQ(m.c.getPc(), 0x1004); }
	{ Machine m; runFpp(m, SUBF, fb(5.0f), fb(2.0f));		// reg2 - reg1
	  CHECK_EQ(m.c.getReg(2), fb(-3.0f)); CHECK(fl(m, V810_PSW_S)); CHECK(fl(m, V810_PSW_CY)); CHECK(!fl(m, V810_PSW_OV)); }
	{ Machine m; runFpp(m, MULF, fb(-3.0f), fb(2.0f));
	  CHECK_EQ(m.c.getReg(2), fb(-6.0f)); CHECK(fl(m, V810_PSW_S)); }
	{ Machine m; runFpp(m, DIVF, fb(4.0f), fb(1.0f));		// reg2 / reg1
	  CHECK_EQ(m.c.getReg(2), fb(0.25f)); }
	{ Machine m; runFpp(m, ADDF, fb(1.0f), fb(-1.0f));		// 等しい絶対値で符号違い → +0 
	  CHECK_EQ(m.c.getReg(2), 0); CHECK(fl(m, V810_PSW_Z)); CHECK(!fl(m, V810_PSW_S)); }
	{ Machine m; runFpp(m, MULF, fb(5.0f), 0);				// 0 * x = 0（符号は排他的論理和）
	  CHECK_EQ(m.c.getReg(2), 0); CHECK(fl(m, V810_PSW_Z)); }
	{ Machine m; runFpp(m, DIVF, fb(3.0f), 0);				// 0 / x = 0 
	  CHECK_EQ(m.c.getReg(2), 0); CHECK(fl(m, V810_PSW_Z)); }
	// サイクル 
	{ Machine m; Code c; c.push_back((u16)(0x3E << 10 | 2 << 5 | 1)); c.push_back((u16)(DIVF << 10)); m.load(c);
	  m.c.setReg(1, fb(2.0f)); m.c.setReg(2, fb(1.0f)); CHECK_EQ(m.cpu.step(), 44); }
}

static void testFppRandom()
{
	puts("fpp: ホストの float 演算との比較（正規化数のランダム値）");
	u32 seed = 777;
	auto rnd32 = [&]() { seed = seed * 1664525u + 1013904223u; return seed; };
	int bad = 0;
	for (int i = 0; i < 20000; i++) {
		// 指数を絞って、オーバーフロー／アンダーフローを避ける 
		u32 a = (rnd32() & 0x807FFFFFu) | ((100 + rnd32() % 56) << 23);
		u32 b = (rnd32() & 0x807FFFFFu) | ((100 + rnd32() % 56) << 23);
		float fa = bf(a), fbv = bf(b);
		for (int sub = ADDF; sub <= DIVF; sub++) {
			float e = (sub == ADDF) ? fa + fbv : (sub == SUBF) ? fa - fbv : (sub == MULF) ? fa * fbv : fa / fbv;
			Machine m; runFpp(m, sub, b, a);
			bool ok = true;
			bool tiny = (e != 0 && fabsf(e) < FLT_MIN);
			if (!tiny && m.c.getReg(2) != fb(e)) ok = false;
			if (!tiny && !isinf(e)) {
				if (fl(m, V810_PSW_S) != (fb(e) >> 31 != 0)) ok = false;
				if (fl(m, V810_PSW_Z) != ((fb(e) << 1) == 0)) ok = false;
				// 精度低下フラグ：double で厳密に表せるか 
				double ex = (sub == ADDF) ? (double)fa + fbv : (sub == SUBF) ? (double)fa - fbv : (sub == MULF) ? (double)fa * fbv : (double)fa / fbv;
				if (sub != DIVF && fl(m, V810_PSW_FPR) != ((double)e != ex)) ok = false;
			}
			if (!ok) { if (bad < 5) printf("  sub=%d a=%08X b=%08X got=%08X exp=%08X\n", sub, a, b, m.c.getReg(2), fb(e)); bad++; }
		}
	}
	CHECK_EQ(bad, 0);
}

static void testFppExceptions()
{
	puts("fpp: 例外（予約オペランド、ゼロ除算、無効演算、オーバーフロー、アンダーフロー）");
	const u32 INF = 0x7F800000, NAN_ = 0x7FC00000, DEN = 0x00000001;
	u32 bad[3] = { INF, NAN_, DEN };
	for (int k = 0; k < 3; k++) {
		for (int which = 0; which < 2; which++) {
			Machine m; m.c.setFlag(V810_PSW_Z, true);
			runFpp(m, ADDF, which ? fb(1.0f) : bad[k], which ? bad[k] : fb(1.0f));
			CHECK_EQ(m.c.getPc(), 0xFFFFFF60);
			CHECK_EQ(m.c.getSreg(V810_SR_EIPC), 0x1000);					// 復帰PCは命令自身 
			CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFF60);
			CHECK(fl(m, V810_PSW_FRO));
			CHECK_EQ(m.c.getReg(2), which ? bad[k] : fb(1.0f));			// reg2 は変わらない 
			CHECK(m.c.getSreg(V810_SR_EIPSW) & V810_PSW_FRO);
			CHECK(m.c.getSreg(V810_SR_EIPSW) & V810_PSW_Z);				// 他のフラグも変わらない 
		}
	}
	{ Machine m; runFpp(m, CMPF, INF, fb(1.0f)); CHECK_EQ(m.c.getPc(), 0xFFFFFF60); }
	{ Machine m; runFpp(m, CVTSW, NAN_, 5); CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK_EQ(m.c.getReg(2), 5); }
	{ Machine m; runFpp(m, TRNCSW, DEN, 5); CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK_EQ(m.c.getReg(2), 5); }
	{ Machine m; runFpp(m, CVTWS, 0x7FC00000, 9); CHECK_EQ(m.c.getPc(), 0x1004); }	// 整数→浮動小数点は予約にならない 
	{ Machine m; runFpp(m, DIVF, 0, fb(3.0f));						// x / 0 → FZD 
	  CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFF68); CHECK(fl(m, V810_PSW_FZD)); CHECK_EQ(m.c.getReg(2), fb(3.0f)); }
	{ Machine m; runFpp(m, DIVF, 0, 0);								// 0 / 0 → FIV 
	  CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFF70); CHECK(fl(m, V810_PSW_FIV)); }
	{ Machine m; runFpp(m, MULF, fb(3.0e38f), fb(10.0f));			// オーバーフロー 
	  CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFF64); CHECK(fl(m, V810_PSW_FOV));
	  float scaled = (float)ldexp(3.0e38 * 10.0, -192);
	  CHECK_EQ(m.c.getReg(2), fb(scaled)); }
	{ Machine m; runFpp(m, MULF, fb(1.0e-30f), fb(1.0e-30f));		// アンダーフロー：例外なし、結果0、FUD 
	  CHECK_EQ(m.c.getPc(), 0x1004); CHECK(fl(m, V810_PSW_FUD)); CHECK_EQ(m.c.getReg(2), 0); CHECK(fl(m, V810_PSW_Z)); }
	{ Machine m; runFpp(m, DIVF, fb(3.0f), fb(1.0f));				// 1/3 は不正確：FPR だけ、例外なし 
	  CHECK_EQ(m.c.getPc(), 0x1004); CHECK(fl(m, V810_PSW_FPR)); CHECK_EQ(m.c.getReg(2), fb(1.0f / 3.0f)); }
	{ Machine m; m.c.setFlag(V810_PSW_FPR | V810_PSW_FUD, true);	// フラグは累積する 
	  runFpp(m, ADDF, fb(1.0f), fb(1.0f)); CHECK(fl(m, V810_PSW_FPR)); CHECK(fl(m, V810_PSW_FUD)); }
}

static void testFppConvert()
{
	puts("fpp: CMPF / CVT / TRNC");
	{ Machine m; runFpp(m, CMPF, fb(3.0f), fb(2.0f));				// 2 - 3 < 0 
	  CHECK(fl(m, V810_PSW_S)); CHECK(fl(m, V810_PSW_CY)); CHECK(!fl(m, V810_PSW_Z)); CHECK_EQ(m.c.getReg(2), fb(2.0f)); }
	{ Machine m; runFpp(m, CMPF, fb(2.0f), fb(2.0f)); CHECK(fl(m, V810_PSW_Z)); CHECK(!fl(m, V810_PSW_S)); }
	{ Machine m; runFpp(m, CMPF, fb(1.0f), fb(2.0f)); CHECK(!fl(m, V810_PSW_S)); CHECK(!fl(m, V810_PSW_Z)); }
	{ Machine m; runFpp(m, CVTWS, (u32)-5, 0); CHECK_EQ(m.c.getReg(2), fb(-5.0f)); CHECK(fl(m, V810_PSW_S)); CHECK(fl(m, V810_PSW_CY)); }
	{ Machine m; runFpp(m, CVTWS, 0, 7); CHECK_EQ(m.c.getReg(2), 0); CHECK(fl(m, V810_PSW_Z)); }
	{ Machine m; runFpp(m, CVTWS, 16777217, 0); CHECK_EQ(m.c.getReg(2), fb(16777216.0f)); CHECK(fl(m, V810_PSW_FPR)); }
	{ Machine m; runFpp(m, CVTWS, 16777216, 0); CHECK(!fl(m, V810_PSW_FPR)); }
	{ Machine m; runFpp(m, CVTSW, fb(2.5f), 0); CHECK_EQ(m.c.getReg(2), 2); CHECK(fl(m, V810_PSW_FPR)); }		// 偶数丸め 
	{ Machine m; runFpp(m, CVTSW, fb(3.5f), 0); CHECK_EQ(m.c.getReg(2), 4); }
	{ Machine m; runFpp(m, CVTSW, fb(-2.5f), 0); CHECK_EQ(m.c.getReg(2), (u32)-2); CHECK(fl(m, V810_PSW_S)); }
	{ Machine m; runFpp(m, CVTSW, fb(7.0f), 0); CHECK_EQ(m.c.getReg(2), 7); CHECK(!fl(m, V810_PSW_FPR)); }
	{ Machine m; m.c.setFlag(V810_PSW_CY, true); runFpp(m, CVTSW, fb(7.0f), 0); CHECK(fl(m, V810_PSW_CY)); }	// CY は変わらない 
	{ Machine m; runFpp(m, TRNCSW, fb(2.9f), 0); CHECK_EQ(m.c.getReg(2), 2); CHECK(fl(m, V810_PSW_FPR)); }
	{ Machine m; runFpp(m, TRNCSW, fb(-2.9f), 0); CHECK_EQ(m.c.getReg(2), (u32)-2); }
	{ Machine m; runFpp(m, TRNCSW, fb(0.5f), 0); CHECK_EQ(m.c.getReg(2), 0); CHECK(fl(m, V810_PSW_Z)); }
	{ Machine m; runFpp(m, TRNCSW, fb(-2147483648.0f), 0); CHECK_EQ(m.c.getReg(2), 0x80000000); CHECK_EQ(m.c.getPc(), 0x1004); }
	{ Machine m; runFpp(m, TRNCSW, fb(2147483648.0f), 9);			// 範囲外 → FIV、reg2 は変わらない 
	  CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFF70); CHECK_EQ(m.c.getReg(2), 9); }
	{ Machine m; runFpp(m, CVTSW, fb(-3.0e10f), 9); CHECK_EQ(m.c.getPc(), 0xFFFFFF60); CHECK(fl(m, V810_PSW_FIV)); }
	// サイクル 
	{ Machine m; Code c; c.push_back((u16)(0x3E << 10 | 2 << 5 | 1)); c.push_back((u16)(CVTSW << 10)); m.load(c);
	  m.c.setReg(1, fb(1.0f)); CHECK_EQ(m.cpu.step(), 9); }
	// 予約のサブオペコード（XB、XH、REV、MPYHW、その他）
	for (int sub = 0; sub < 64; sub++) {
		bool valid = (sub == 0 || (sub >= 2 && sub <= 7) || sub == 0x0B);
		if (valid) continue;
		Machine m; runFpp(m, sub, 1, 2);
		CHECK_EQ(m.c.getPc(), 0xFFFFFF90);
	}
}

// ---- アドレストラップ、命令キャッシュ ----
// システムレジスタへ書く（LDSR を置いて1命令実行する。キャッシュのエントリ100に入る位置に置き、他のエントリを壊さない）
static void ldsr(Machine &m, int sr, u32 val)
{
	Code c; f2(c, LDSR, sr, 9);
	m.load(c, 0x2320);
	m.c.setReg(9, val);
	m.cpu.step();
}

static void testAddressTrap()
{
	puts("address trap");
	{
		Machine m; Code c;
		f2(c, MOVI, 1, 1); f2(c, MOVI, 2, 2); f2(c, MOVI, 3, 3);
		m.load(c);
		m.c.setSreg(V810_SR_ADTRE, 0x1002);
		m.c.setFlag(V810_PSW_AE, true);
		m.cpu.step();												// 0x1000 は実行される 
		CHECK_EQ(m.c.getReg(1), 1);
		m.cpu.step();												// 0x1002 の手前で例外 
		CHECK_EQ(m.c.getPc(), 0xFFFFFFC0);
		CHECK_EQ(m.c.getReg(2), 0);										// 実行されていない 
		CHECK_EQ(m.c.getSreg(V810_SR_EIPC), 0x1002);
		CHECK_EQ(m.c.getSreg(V810_SR_ECR) & 0xFFFF, 0xFFC0);
		CHECK(!m.c.isFlag(V810_PSW_AE));								// AE はクリア、EIPSW には残る 
		CHECK(m.c.getSreg(V810_SR_EIPSW) & V810_PSW_AE);
		CHECK(m.c.isFlag(V810_PSW_EP));
	}
	{
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);			// AE=0 ならトラップしない 
		m.c.setSreg(V810_SR_ADTRE, 0x1000);
		m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 1);
	}
	{
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);			// ADTRE の bit0 は常に0 
		ldsr(m, V810_SR_ADTRE, 0x1001);
		CHECK_EQ(m.c.getSreg(V810_SR_ADTRE), 0x1000);
	}
	{
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);			// 割り込みのほうが優先 
		m.c.setSreg(V810_SR_ADTRE, 0x1000);
		m.c.setFlag(V810_PSW_AE, true);
		m.cpu.setInt(true, 5);
		m.cpu.step();
		CHECK_EQ(m.c.getPc(), 0xFFFFFE50);
	}
}

static void testICache()
{
	puts("instruction cache");
	{
		// キャッシュ有効の間は、メモリを書き換えても古い命令が実行される。クリアすると見える 
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE);
		CHECK_EQ(m.c.getSreg(V810_SR_CHCW), V810_CHCW_ICE);
		m.c.setPc(0x1000); m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 1);

		Code c2; f2(c2, MOVI, 2, 1); m.load(c2);
		m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 1);										// 古いまま 

		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE | V810_CHCW_ICC | (128u << V810_CHCW_CEC_SHIFT));
		CHECK_EQ(m.c.getSreg(V810_SR_CHCW), V810_CHCW_ICE);				// ICC は読むと0 
		m.c.setPc(0x1000); m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 2);
	}
	{
		// 無効のときはキャッシュを通らない 
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);
		m.cpu.step();
		Code c2; f2(c2, MOVI, 2, 1); m.load(c2);
		m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 2);
	}
	{
		// 一部のエントリだけクリア（CEN/CEC）。エントリ番号は (addr>>3)&127 
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);				// 0x1000 → エントリ0
		Code d; f2(d, MOVI, 1, 1); m.load(d, 0x1008);					// 0x1008 → エントリ1
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE);
		m.c.setPc(0x1000); m.cpu.step();
		m.c.setPc(0x1008); m.cpu.step();
		Code n; f2(n, MOVI, 7, 1); m.load(n, 0x1000); m.load(n, 0x1008);
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE | V810_CHCW_ICC | (1u << V810_CHCW_CEC_SHIFT) | (1u << V810_CHCW_CEN_SHIFT));
		m.c.setReg(1, 0); m.c.setPc(0x1000); m.cpu.step(); CHECK_EQ(m.c.getReg(1), 1);	// エントリ0は古いまま 
		m.c.setReg(1, 0); m.c.setPc(0x1008); m.cpu.step(); CHECK_EQ(m.c.getReg(1), 7);	// エントリ1はクリア済み 
		// CEN >= 128 は何もしない 
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE | V810_CHCW_ICC | (4u << V810_CHCW_CEC_SHIFT) | (128u << V810_CHCW_CEN_SHIFT));
		m.c.setReg(1, 0); m.c.setPc(0x1000); m.cpu.step(); CHECK_EQ(m.c.getReg(1), 1);
	}
	{
		// 同じエントリに入る別のブロック（1Kバイト離れたアドレス）は入れ替わる 
		Machine m; Code a; f2(a, MOVI, 1, 1); m.load(a, 0x1000);
		Code b; f2(b, MOVI, 2, 1); m.load(b, 0x1400);
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE);
		m.c.setPc(0x1000); m.cpu.step();
		m.c.setPc(0x1400); m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 2);
		Code a2; f2(a2, MOVI, 5, 1); m.load(a2, 0x1000);
		m.c.setPc(0x1000); m.cpu.step();
		CHECK_EQ(m.c.getReg(1), 5);										// 入れ替わったので読み直される 
	}
	{
		// ダンプとリストア 
		Machine m; Code c; f2(c, MOVI, 1, 1); m.load(c);
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE);
		m.c.setPc(0x1000); m.cpu.step();
		u32 word0 = m.bus.read32(0x1000);
		ldsr(m, V810_SR_CHCW, V810_CHCW_ICE | V810_CHCW_ICD | 0x8000);
		CHECK_EQ(m.bus.read32(0x8000), word0);						// ブロック0 のサブブロック0 
		CHECK_EQ(m.bus.read32(0x8000 + 1024), (0x1000u >> 10) | (1u << 22));	// タグ 
		CHECK_EQ(m.bus.read32(0x8000 + 1024 + 4), 0);				// エントリ1は無効 

		// 別の命令をダンプ領域に作ってリストア → メモリと違う命令が実行される 
		Machine m2; Code old; f2(old, MOVI, 1, 1); m2.load(old);
		Code fake; f2(fake, MOVI, 3, 1); m2.load(fake, 0x9000);
		m2.bus.write32(0x9000 + 1024, (0x1000u >> 10) | (1u << 22));
		ldsr(m2, V810_SR_CHCW, V810_CHCW_ICR | 0x9000);				// ICE=0 のままリストア 
		ldsr(m2, V810_SR_CHCW, V810_CHCW_ICE);
		m2.c.setPc(0x1000); m2.cpu.step();
		CHECK_EQ(m2.c.getReg(1), 3);
	}
	{
		// リセットでキャッシュは無効 
		Machine m; ldsr(m, V810_SR_CHCW, V810_CHCW_ICE);
		m.cpu.reset();
		CHECK_EQ(m.c.getSreg(V810_SR_CHCW), 0);
		CHECK(!m.c.icache()->isEnabled());
	}
}

static void testBusWait()
{
	puts("バスの待ち");
	Machine m; Code c;
	f2(c, MOVI, 1, 3);
	f2(c, MOVI, 2, 4);
	m.load(c);
	m.bus.pending = 5;
	CHECK_EQ(m.cpu.step(), 6);			// 1サイクル + バスの待ち5
	CHECK_EQ(m.cpu.step(), 1);			// 待ちは1回で消える
	CHECK_EQ(m.cpu.cycles(), 7);
}

int main()
{
	testReset();
	testMovAdd();
	testR0();
	testLogicShift();
	testImm();
	testBranch();
	testMem();
	testMulDiv();
	testTrapReti();
	testIllegal();
	testNoLeak();
	testClock();
	testInterrupt();
	testBstrArith();
	testBstrSearch();
	testBstrInterrupt();
	testBstrIllegal();
	testFppBasic();
	testFppRandom();
	testFppExceptions();
	testFppConvert();
	testAddressTrap();
	testICache();
	testBusWait();
	printf("\n%d checks, %d failed\n", gCount, gFail);
	return gFail ? 1 : 0;
}
