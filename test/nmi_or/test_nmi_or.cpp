//--------------------------------------------------------------------------------------------------
// File		: test_nmi_or.cpp
// Desc		: NMI の合流（NmiOr）の単体テスト
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/nmi_or.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

class CpuProbe : public ICpu {
public:
	CpuProbe() : nmi(false), calls(0) { }
	void reset() override { }
	void process() override { }
	void onClock(u32 cycles) override { }
	void setInt(bool a, u32 l) override { }
	void setNmi(bool a) override { nmi = a; calls++; }
	bool nmi;
	int calls;
};

static void testOr()
{
	puts("or");
	CpuProbe cpu;
	NmiOr n(&cpu);
	IIrqLine *itc = n.input(NMIOR_INPUT_ITC);
	IIrqLine *pio = n.input(NMIOR_INPUT_PIO);
	CHECK(itc != nullptr);
	CHECK(pio != nullptr);
	CHECK(itc != pio);
	CHECK(n.input(NMIOR_INPUT_COUNT) == nullptr);
	CHECK(!cpu.nmi);
	CHECK(!n.isAsserted());

	// どちらか一方で出る。変わったときだけ CPU に伝える 
	itc->setIrq(true);
	CHECK(cpu.nmi);
	CHECK_EQ(cpu.calls, 1);
	itc->setIrq(true);
	CHECK_EQ(cpu.calls, 1);

	// 両方出ている間は、片方が下がっても出たまま。立ち上がりは、増えない 
	pio->setIrq(true);
	CHECK_EQ(cpu.calls, 1);
	itc->setIrq(false);
	CHECK(cpu.nmi);
	CHECK_EQ(cpu.calls, 1);
	pio->setIrq(false);
	CHECK(!cpu.nmi);
	CHECK_EQ(cpu.calls, 2);

	// もう一方だけでも出る 
	pio->setIrq(true);
	CHECK(cpu.nmi);
	CHECK_EQ(cpu.calls, 3);
	pio->setIrq(false);
	CHECK(!cpu.nmi);
}

static void testNoCpu()
{
	puts("no cpu");
	NmiOr n(nullptr);
	n.input(NMIOR_INPUT_PIO)->setIrq(true);
	CHECK(n.isAsserted());
	n.input(NMIOR_INPUT_PIO)->setIrq(false);
	CHECK(!n.isAsserted());
}

int main()
{
	testOr();
	testNoCpu();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
