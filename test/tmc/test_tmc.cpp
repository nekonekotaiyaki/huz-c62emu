//--------------------------------------------------------------------------------------------------
// File		: test_tmc.cpp
// Desc		: タイマ制御部（TMC）の単体テスト（FXGA_GA.WRI 第2章、FXGABOAD.WRI 2.6から）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/tmc/tmc_core.h"
#include "emu/bus/bus_core.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// 要求線の状態を受けるだけ 
class LineProbe : public IIrqLine {
public:
	LineProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

// カウント1つぶんのシステムクロック 
#define	TICK	(TMC_CLOCK_DIV)

static void testReset()
{
	puts("reset");
	tmc::Core c;
	c.reset();
	CHECK_EQ(c.readReg(TMC_REG_TCR), 0);
	CHECK_EQ(c.readReg(TMC_REG_TMR), 0xFFFF);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0xFFFF);

	// TCE が0の間は進まない 
	c.onClock(TICK * 100);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0xFFFF);
	CHECK_EQ(c.readReg(TMC_REG_TCR), 0);
}

static void testRegs()
{
	puts("regs");
	tmc::Core c;
	c.reset();
	// TCR は3ビットだけ 
	c.writeReg(TMC_REG_TCR, 0xFFFF);
	CHECK_EQ(c.readReg(TMC_REG_TCR), 0x07);
	c.writeReg(TMC_REG_TCR, 0x0000);
	CHECK_EQ(c.readReg(TMC_REG_TCR), 0x00);
	// TMR は16ビット 
	c.writeReg(TMC_REG_TMR, 0x1234);
	CHECK_EQ(c.readReg(TMC_REG_TMR), 0x1234);
	// TCE が0の間は DWC に反映しない。DWC は書けない 
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0xFFFF);
	c.writeReg(TMC_REG_DWC, 0x5555);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0xFFFF);
	CHECK_EQ(c.readReg(3), 0);
	// リセットで戻る 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	c.reset();
	CHECK_EQ(c.readReg(TMC_REG_TCR), 0);
	CHECK_EQ(c.readReg(TMC_REG_TMR), 0xFFFF);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0xFFFF);
}

static void testCount()
{
	puts("count");
	tmc::Core c;
	c.reset();
	c.writeReg(TMC_REG_TMR, 100);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 100);		// 0→1 で TMR を読み込む 

	// 30サイクルで1つ。端数は持ち越す 
	c.onClock(29);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 100);
	c.onClock(1);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 99);
	c.onClock(15);
	c.onClock(15);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 98);
	// 1ライン（2730サイクル）は91カウント 
	c.onClock(2730);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 7);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE);	// まだボローしていない 

	// TCE を落とすと止まり、DWC は残る。再び立てると TMR から 
	c.writeReg(TMC_REG_TCR, 0);
	c.onClock(TICK * 5);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 7);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 100);
	// すでに1のときに TCR を書いても読み込まない 
	c.onClock(TICK * 10);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 90);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE | TMC_TCR_TIEN);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 90);
}

static void testBorrow()
{
	puts("borrow");
	tmc::Core c;
	c.reset();
	c.writeReg(TMC_REG_TMR, 10);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);

	// TMR カウントで1周期。その手前ではボローしない 
	c.onClock(TICK * 9);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 1);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE);
	c.onClock(TICK);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 10);			// TMR を読み直して続ける 

	// TIREQ に0を書くとクリア。そのあともカウントは続く 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE);
	c.onClock(TICK * 3);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 7);
	c.onClock(TICK * 7);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);

	// 一度に何周期ぶん渡しても、周期は崩れない（10カウント × 7周期 + 4） 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	c.onClock(TICK * (10 * 7 + 4));
	CHECK_EQ(c.readReg(TMC_REG_DWC), 6);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);

	// カウント中の TMR の書き換えは、次のボローで使う 
	c.writeReg(TMC_REG_TMR, 3);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 6);
	c.onClock(TICK * 6);						// 6→…→1 まで5、次でボロー 
	CHECK_EQ(c.readReg(TMC_REG_DWC), 3);
	c.onClock(TICK * 3);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 3);

	// TMR=1 は毎カウントボロー 
	c.writeReg(TMC_REG_TMR, 1);
	c.writeReg(TMC_REG_TCR, 0);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	c.onClock(TICK);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 1);
}

static void testFullCount()
{
	puts("full");
	tmc::Core c;
	c.reset();
	// FFFF は 65535 カウントで1周期（45.77048ms） 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	c.onClock(TICK * 65534);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 1);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE);
	c.onClock(TICK);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0xFFFF);
	// 1周期は、システムクロックで 65535 * 30 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	c.onClock(65535 * 30 - 1);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE);
	c.onClock(1);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);
}

static void testZero()
{
	puts("zero");
	tmc::Core c;
	c.reset();
	LineProbe l;
	c.setIrqLine(&l);
	// TMR=0 は禁止だが、書ける。毎カウントでボローし、割り込みが止まらなくなる 
	c.writeReg(TMC_REG_TMR, 0);
	CHECK_EQ(c.readReg(TMC_REG_TMR), 0);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE | TMC_TCR_TIEN);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0);
	CHECK(!l.asserted);
	c.onClock(TICK);
	CHECK(l.asserted);
	CHECK_EQ(c.readReg(TMC_REG_DWC), 0);
	// ハンドラが TIREQ をクリアしても、次のカウントでまた立つ 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE | TMC_TCR_TIEN);
	CHECK(!l.asserted);
	c.onClock(TICK * 1000);
	CHECK(l.asserted);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE | TMC_TCR_TIEN);
	c.onClock(TICK - 1);
	CHECK(!l.asserted);
	c.onClock(1);
	CHECK(l.asserted);
}

static void testIrq()
{
	puts("irq");
	tmc::Core c;
	c.reset();
	LineProbe l;
	c.setIrqLine(&l);
	CHECK(!l.asserted);
	CHECK_EQ(l.calls, 1);					// つないだときに、今の状態を伝える 

	c.writeReg(TMC_REG_TMR, 2);
	// TIEN なしでは、TIREQ が立っても出ない 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE);
	c.onClock(TICK * 2);
	CHECK_EQ(c.readReg(TMC_REG_TCR), TMC_TCR_TCE | TMC_TCR_TIREQ);
	CHECK(!l.asserted);
	// TIEN を立てると、立っている TIREQ で出る 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE | TMC_TCR_TIREQ | TMC_TCR_TIEN);
	CHECK(l.asserted);
	// TIREQ に0を書くと下がる 
	int n = l.calls;
	c.writeReg(TMC_REG_TCR, TMC_TCR_TCE | TMC_TCR_TIEN);
	CHECK(!l.asserted);
	CHECK_EQ(l.calls, n + 1);
	// 次のボローで出る。変化したときだけ伝える 
	c.onClock(TICK);
	CHECK(!l.asserted);
	c.onClock(TICK);
	CHECK(l.asserted);
	n = l.calls;
	c.onClock(TICK * 5);
	c.writeReg(TMC_REG_TMR, 5);
	CHECK_EQ(l.calls, n);
	// TCE を落とすと、TIREQ が残っていても出ない 
	c.writeReg(TMC_REG_TCR, TMC_TCR_TIREQ | TMC_TCR_TIEN);
	CHECK(!l.asserted);
	c.writeReg(TMC_REG_TCR, TMC_TCR_TIREQ | TMC_TCR_TIEN | TMC_TCR_TCE);
	CHECK(l.asserted);

	// ソフトから、3つのビットに1を書いて割り込みを起こせる 
	c.writeReg(TMC_REG_TCR, 0);
	CHECK(!l.asserted);
	c.writeReg(TMC_REG_TCR, 0x07);
	CHECK(l.asserted);

	// リセットで下がる 
	c.reset();
	CHECK(!l.asserted);

	// 外す。つなぎ直したときは、今の状態をすぐ伝える 
	c.writeReg(TMC_REG_TCR, 0x07);
	CHECK(l.asserted);
	c.setIrqLine(nullptr);
	c.reset();
	CHECK(l.asserted);				// 外した後は、触らない 
	c.writeReg(TMC_REG_TCR, 0x07);
	LineProbe l2;
	c.setIrqLine(&l2);
	CHECK(l2.asserted);
}

static void testViaBus()
{
	puts("via bus");
	bus::Core b(2 * 1024 * 1024);
	tmc::Core c;
	c.reset();
	CHECK(b.attachReg(bus::BUSDEV_TIMER, &c));
	// TCR=0F00、TMR=0F80、DWC=0FC0 
	CHECK_EQ(b.read16(0x80000F80), 0xFFFF);
	b.write16(0x80000F80, 20);
	CHECK_EQ(b.read16(0x80000F80), 20);
	b.write16(0x80000F00, TMC_TCR_TCE);
	CHECK_EQ(b.read16(0x80000F00), TMC_TCR_TCE);
	CHECK_EQ(b.read16(0x80000FC0), 20);
	c.onClock(TICK * 3);
	CHECK_EQ(b.read16(0x80000FC0), 17);
	// DWC は書けない 
	b.write16(0x80000FC0, 0x1234);
	CHECK_EQ(b.read16(0x80000FC0), 17);
	c.onClock(TICK * 17);
	CHECK_EQ(b.read16(0x80000F00), TMC_TCR_TCE | TMC_TCR_TIREQ);
	b.write16(0x80000F00, TMC_TCR_TCE);
	CHECK_EQ(b.read16(0x80000F00), TMC_TCR_TCE);
}

int main()
{
	testReset();
	testRegs();
	testCount();
	testBorrow();
	testFullCount();
	testZero();
	testIrq();
	testViaBus();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
