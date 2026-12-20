//--------------------------------------------------------------------------------------------------
// File		: test_itc.cpp
// Desc		: 割り込みコントローラ（ITC）の単体テスト（FXGA_GA.WRI 第3章、FXGABOAD.WRI 2.7から）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/itc/itc_core.h"
#include "emu/bus/bus_core.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// INT、NMI を受けるだけの CPU 
class CpuProbe : public ICpu {
public:
	CpuProbe() : asserted(false), level(0), intCalls(0) { }
	void reset() override { }
	void process() override { }
	void onClock(u32 cycles) override { }
	void setInt(bool a, u32 l) override { asserted = a; level = l; intCalls++; }
	void setNmi(bool a) override { }		// ITC は NMI を CPU に直接出さない（IIrqLine に出す）
	bool asserted;
	u32 level;
	int intCalls;
};

// ITC の NMI の出力先 
class NmiProbe : public IIrqLine {
public:
	NmiProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

// ISR のビット位置（資料の並び）
#define	BIT_73		(1 << 0)
#define	BIT_7B		(1 << 1)
#define	BIT_72		(1 << 2)
#define	BIT_7A		(1 << 3)
#define	BIT_KP		(1 << 4)
#define	BIT_EX		(1 << 5)
#define	BIT_TM		(1 << 6)
#define	BIT_AERR	(1 << 7)

static void testReset()
{
	puts("reset");
	CpuProbe cpu;
	NmiProbe nmi;
	itc::Core c(&cpu);
	c.setNmiLine(&nmi);
	c.reset();
	CHECK_EQ(c.readReg(ITC_REG_ISR), 0);
	CHECK_EQ(c.readReg(ITC_REG_IMR), 0x7F);			// 全部禁止
	CHECK_EQ(c.readReg(ITC_REG_ILR0), (4 << 9) | (5 << 6) | (6 << 3) | 7);	// 7A=100 72=101 7B=110 73=111
	CHECK_EQ(c.readReg(ITC_REG_ILR1), (1 << 6) | (2 << 3) | 3);				// TM=001 EX=010 KP=011
	CHECK(!cpu.asserted);
	CHECK(!nmi.asserted);
}

static void testMaskAndStatus()
{
	puts("mask and status");
	CpuProbe cpu;
	itc::Core c(&cpu);
	c.reset();
	IIrqLine *l73 = c.irqLine(ITC_LINE_C6273);
	IIrqLine *l7A = c.irqLine(ITC_LINE_C6270A);
	IIrqLine *lTM = c.irqLine(ITC_LINE_TIMER);

	// マスク中でも、ISR には出る。CPU には出ない
	l73->setIrq(true);
	CHECK_EQ(c.readReg(ITC_REG_ISR), BIT_73);
	CHECK(!cpu.asserted);

	// マスクを外すと INT。レベルは 73 の初期値 7 に 8 を足した 15
	c.writeReg(ITC_REG_IMR, 0x7F & ~BIT_73);
	CHECK_EQ(c.readReg(ITC_REG_IMR), 0x7F & ~BIT_73);
	CHECK(cpu.asserted);
	CHECK_EQ(cpu.level, 15);

	// 要求を下げると INT も下がる。ISR も下がる（ラッチしない）
	l73->setIrq(false);
	CHECK(!cpu.asserted);
	CHECK_EQ(c.readReg(ITC_REG_ISR), 0);

	// 複数: 一番高いレベル。7A(4) と TM(1) では 7A。7A を下げると TM
	c.writeReg(ITC_REG_IMR, 0);
	l7A->setIrq(true);
	lTM->setIrq(true);
	CHECK_EQ(c.readReg(ITC_REG_ISR), BIT_7A | BIT_TM);
	CHECK(cpu.asserted);
	CHECK_EQ(cpu.level, 12);
	l7A->setIrq(false);
	CHECK_EQ(cpu.level, 9);
	lTM->setIrq(false);
	CHECK(!cpu.asserted);

	// 各ビット位置
	const struct { ItcLine line; u32 bit; } t[] = {
		{ ITC_LINE_C6273, BIT_73 }, { ITC_LINE_C6270B, BIT_7B }, { ITC_LINE_C6272, BIT_72 },
		{ ITC_LINE_C6270A, BIT_7A }, { ITC_LINE_KPORT, BIT_KP }, { ITC_LINE_EXT, BIT_EX }, { ITC_LINE_TIMER, BIT_TM }
	};
	for (int i = 0; i < 7; i++) {
		c.irqLine(t[i].line)->setIrq(true);
		CHECK_EQ(c.readReg(ITC_REG_ISR), t[i].bit);
		c.irqLine(t[i].line)->setIrq(false);
	}
	CHECK(c.irqLine(ITC_LINE_COUNT) == nullptr);

	// マスクを書き戻すと、立ったままの要求が INT になる。D7 以上は無視
	l73->setIrq(true);
	c.writeReg(ITC_REG_IMR, 0xFF80);
	CHECK_EQ(c.readReg(ITC_REG_IMR), 0x00);
	c.writeReg(ITC_REG_IMR, 0xFFFF);
	CHECK_EQ(c.readReg(ITC_REG_IMR), 0x7F);
	CHECK(!cpu.asserted);
}

static void testLevel()
{
	puts("level");
	CpuProbe cpu;
	itc::Core c(&cpu);
	c.reset();

	// 全部マスクされているときは変えられる
	c.writeReg(ITC_REG_ILR0, (0 << 9) | (1 << 6) | (2 << 3) | 3);
	CHECK_EQ(c.readReg(ITC_REG_ILR0), (0 << 9) | (1 << 6) | (2 << 3) | 3);
	c.writeReg(ITC_REG_ILR1, 0xFFFF);		// 上位ビットは読むと0。3つとも7
	CHECK_EQ(c.readReg(ITC_REG_ILR1), (7 << 6) | (7 << 3) | 7);
	c.writeReg(ITC_REG_ILR1, (1 << 6) | (2 << 3) | 3);

	// 新しいレベルで出る。7A は 0（INT8）、73 は 3（INT B）
	c.irqLine(ITC_LINE_C6270A)->setIrq(true);
	c.writeReg(ITC_REG_IMR, 0x7F & ~BIT_7A);
	CHECK(cpu.asserted);
	CHECK_EQ(cpu.level, 8);

	// マスクが全部でないときは、書いても変わらない
	c.writeReg(ITC_REG_ILR0, (7 << 9));
	CHECK_EQ(c.readReg(ITC_REG_ILR0), (0 << 9) | (1 << 6) | (2 << 3) | 3);
	CHECK_EQ(cpu.level, 8);

	// 全部マスクに戻すと、また変えられる
	c.writeReg(ITC_REG_IMR, 0x7F);
	c.writeReg(ITC_REG_ILR0, (7 << 9));
	CHECK_EQ(c.readReg(ITC_REG_ILR0), (7 << 9));
	c.writeReg(ITC_REG_IMR, 0x7F & ~BIT_7A);
	CHECK_EQ(cpu.level, 15);

	// 状態が変わらないときは CPU を呼び直さない
	int n = cpu.intCalls;
	c.irqLine(ITC_LINE_C6270A)->setIrq(true);
	CHECK_EQ(cpu.intCalls, n);
}

static void testAddressError()
{
	puts("address error");
	CpuProbe cpu;
	NmiProbe nmi;
	itc::Core c(&cpu);
	c.setNmiLine(&nmi);
	c.reset();

	// NMI。マスクとは関係なく出る。クリアするまで残る
	c.setAddressError();
	CHECK_EQ(c.readReg(ITC_REG_ISR), BIT_AERR);
	CHECK(nmi.asserted);
	CHECK(!cpu.asserted);
	c.setAddressError();
	CHECK_EQ(nmi.calls, 1);

	// 書き込み（値は見ない）でクリア
	c.writeReg(ITC_REG_ISR, 0x1234);
	CHECK_EQ(c.readReg(ITC_REG_ISR), 0);
	CHECK(!nmi.asserted);

	// リセットでも消える
	c.setAddressError();
	c.reset();
	CHECK_EQ(c.readReg(ITC_REG_ISR), 0);
	CHECK(!nmi.asserted);

	// 出力先をつなぐ前に起きていたら、つないだときに出す。つながなくても動く
	itc::Core d(&cpu);
	d.reset();
	d.setAddressError();
	NmiProbe late;
	d.setNmiLine(&late);
	CHECK(late.asserted);
	itc::Core e(&cpu);
	e.reset();
	e.setAddressError();
	CHECK_EQ(e.readReg(ITC_REG_ISR), BIT_AERR);
}

static void testReset2()
{
	puts("reset keeps pins");
	CpuProbe cpu;
	itc::Core c(&cpu);
	c.reset();
	c.irqLine(ITC_LINE_KPORT)->setIrq(true);
	c.writeReg(ITC_REG_IMR, 0);
	c.writeReg(ITC_REG_IMR, 0);
	CHECK(cpu.asserted);
	c.reset();
	// マスクは全部禁止に戻る。要求線はデバイスの出力なのでそのまま
	CHECK_EQ(c.readReg(ITC_REG_IMR), 0x7F);
	CHECK_EQ(c.readReg(ITC_REG_ISR), BIT_KP);
	CHECK(!cpu.asserted);

	// CPU なしでも動く
	itc::Core n(nullptr);
	n.reset();
	n.irqLine(ITC_LINE_EXT)->setIrq(true);
	n.writeReg(ITC_REG_IMR, 0);
	CHECK(n.isIntAsserted());
	CHECK_EQ(n.intLevel(), 2);
}

// バスのアドレスから触る（I/O イメージ 8000_0E00〜）
static void testViaBus()
{
	puts("via bus");
	CpuProbe cpu;
	NmiProbe nmi;
	itc::Core c(&cpu);
	c.setNmiLine(&nmi);
	c.reset();
	bus::Core b(2 * 1024 * 1024);
	CHECK(b.attachReg(bus::BUSDEV_INTERRUPT, &c));

	CHECK_EQ(b.read16(0x80000E40), 0x7F);
	b.write16(0x80000E40, 0x00);
	CHECK_EQ(b.read16(0x80000E40), 0x00);
	b.write16(0x80000E40, 0x7F);
	b.write16(0x80000E80, (1 << 9) | (2 << 6) | (3 << 3) | 4);
	CHECK_EQ(b.read16(0x80000E80), (1 << 9) | (2 << 6) | (3 << 3) | 4);
	b.write16(0x80000EC0, (5 << 6) | (6 << 3) | 7);
	CHECK_EQ(b.read16(0x80000EC0), (5 << 6) | (6 << 3) | 7);

	// ステータスの読みと、アドレスエラークリアの書きは、同じアドレス
	c.irqLine(ITC_LINE_C6272)->setIrq(true);
	c.setAddressError();
	CHECK_EQ(b.read16(0x80000E00), BIT_72 | BIT_AERR);
	b.write16(0x80000E00, 0);
	CHECK_EQ(b.read16(0x80000E00), BIT_72);
	CHECK(!nmi.asserted);
}

int main()
{
	testReset();
	testMaskAndStatus();
	testLevel();
	testAddressError();
	testReset2();
	testViaBus();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
