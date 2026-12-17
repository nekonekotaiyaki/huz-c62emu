//--------------------------------------------------------------------------------------------------
// File		: test_c6272.cpp
// Desc		: HuC6272 の割り込み出力とSR読み出しのテスト
//			: 割り込み出力は、SR の D10-D14（割り込みステータス）のどれかが立っていること。
//			: クリアの条件は割り込みごとに違う（SRの部分読み出し、RINT、REG.53 など。c6272_reg.h に一覧）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/c6272/c6272_core.h"
#include "emu/c6272/c6272_reg.h"
#include "emu/clock_timing.h"

using namespace c62emu;
using namespace c62emu::c6272;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

class DummyRast : public IKingRasterizer {
public:
	s32 dispatch() override { return (0); }
	void latchBgLine(s32 raster, const BGLINE *line) override { }
};

class DummyReceiver : public IKbusReceiver {
public:
	void onTick(IKbus *kbus) override { }
};

class LineProbe : public IIrqLine {
public:
	LineProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

// Register: 割り込みステータス（D14-D10）のセットとクリアが、ほかのビットに触らない
static void testRegister()
{
	puts("register");
	Register r;
	r.clearSR();
	r.writeAddressReg(0x55);
	r.SET_SR_STAT_BUSY();

	u32 base = r.readStatusReg();
	CHECK_EQ(base & C6272_SR_MASK_AR, 0x55);
	r.SET_SR_STAT_IRQ_SCSIBK();
	r.SET_SR_STAT_IRQ_SCDMA();
	r.SET_SR_STAT_IRQ_SBCODE();
	r.SET_SR_STAT_IRQ_RASTER();
	r.SET_SR_STAT_IRQ_SOUND();
	CHECK_EQ(r.readStatusReg(), base | (0x1f << 10));
	r.CLR_SR_STAT_IRQ_SBCODE();
	CHECK_EQ(r.readStatusReg(), (base | (0x1f << 10)) & ~C6272_SR_STAT_IRQ_SBCODE);
	r.CLR_SR_STAT_IRQ_RASTER();
	r.CLR_SR_STAT_IRQ_SOUND();
	r.CLR_SR_STAT_IRQ_SCSIBK();
	r.CLR_SR_STAT_IRQ_SCDMA();
	CHECK_EQ(r.readStatusReg(), base);
}

static void wrL(Core *c, u16 reg, u16 data)
{
	c->writeAR(0, reg);
	c->writeDR(0, data);
}

// Core: ラスター割り込み。許可がなければ立たない。許可すると立って、SRを読むとクリアされる
static void testCoreRaster()
{
	puts("core raster");
	DummyRast rast;
	DummyReceiver kr, ks;
	Core c(&rast, &kr, &ks);
	LineProbe l;
	c.reset();
	c.setIrqLine(&l);
	CHECK(!l.asserted);

	// 許可なし 
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(!l.asserted);
	CHECK((c.readSR(0) & C6272_SR_STAT_IRQ_RASTER) == 0);

	// 許可 
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(l.asserted);

	// RINT が立っているあいだは、SRを読んでもクリアされない（ラスターごとにまた立つ）。part 1 でも同じ 
	u16 sr = c.readSR(0);
	CHECK((sr & C6272_SR_STAT_IRQ_RASTER) != 0);
	CHECK(l.asserted);
	(void)c.readSR(1);
	CHECK(l.asserted);

	// RINT を下ろしただけではクリアされない。そのあとSRを読むとクリアされる 
	wrL(&c, C6272_REG_KR_CR, 0);
	CHECK(l.asserted);
	(void)c.readSR(1);
	CHECK(l.asserted);
	sr = c.readSR(0);
	CHECK((sr & C6272_SR_STAT_IRQ_RASTER) != 0);	// 読んだ値には残っている 
	CHECK(!l.asserted);
	CHECK((c.readSR(0) & C6272_SR_STAT_IRQ_RASTER) == 0);

	// 下ろしたあとは、ラスターが進んでも立たない 
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(!l.asserted);
}

// 要求線の接続と取り外し。つないだ時点の状態がすぐ伝わる。外したあとは呼ばれない 
static void testAttach()
{
	puts("attach");
	DummyRast rast;
	DummyReceiver kr, ks;
	Core c(&rast, &kr, &ks);
	c.reset();

	// 要求線なしでも動く（ラスター割り込みを立てる）
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}

	LineProbe l;
	c.setIrqLine(&l);
	CHECK(l.asserted);
	CHECK_EQ(l.calls, 1);

	// 下ろす。RINT を下ろして、SR を読む 
	wrL(&c, C6272_REG_KR_CR, 0);
	(void)c.readSR(0);
	CHECK(!l.asserted);

	// 外す
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(l.asserted);
	c.setIrqLine(nullptr);
	int n = l.calls;
	wrL(&c, C6272_REG_KR_CR, 0);
	(void)c.readSR(0);
	CHECK_EQ(l.calls, n);

	// リセットで下がる 
	c.setIrqLine(&l);
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(l.asserted);
	c.reset();
	CHECK(!l.asserted);
}

int main()
{
	testRegister();
	testCoreRaster();
	testAttach();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
