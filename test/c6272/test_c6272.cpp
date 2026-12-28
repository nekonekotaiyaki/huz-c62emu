//--------------------------------------------------------------------------------------------------
// File		: test_c6272.cpp
// Desc		: HuC6272 の割り込み出力とSR読み出し、KS転送のテスト
//			: 割り込み出力は、SR の D10-D14（割り込みステータス）のどれかが立っていること。
//			: クリアの条件は割り込みごとに違う（SRの部分読み出し、RINT、REG.53 など。c6272_reg.h に一覧）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/c6272/c6272_core.h"
#include "emu/c6272/c6272_reg.h"
#include "emu/c6272/c6272_ks.h"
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

// Core: ラスター割り込み。許可がなければ立たない。許可すると、REG.44 のラスターで立って、SRを読むとクリアされる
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
	wrL(&c, C6272_REG_KR_RASTER, 100);
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(!l.asserted);
	CHECK((c.readSR(0) & C6272_SR_STAT_IRQ_RASTER) == 0);

	// 許可。VSYNC から数えて、REG.44 のラスターになったところで立つ 
	c.onVsync();
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	for (int i = 0; i < 99; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(!l.asserted);
	c.onDotClock(C62EMU_CLOCK_DCLK_256);
	CHECK(l.asserted);

	// RINT が立っているあいだは、SRを読んでもクリアされない。part 1 でも同じ 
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
	c.onVsync();
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(!l.asserted);

	// ラスター 0 は、VSYNC で立つ。D15-D9 は見ない 
	wrL(&c, C6272_REG_KR_RASTER, 0xfe00);
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	CHECK(!l.asserted);
	c.onVsync();
	CHECK(l.asserted);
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
	wrL(&c, C6272_REG_KR_RASTER, 100);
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
	c.onVsync();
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
	c.onVsync();
	wrL(&c, C6272_REG_KR_CR, C6272_KR_CR_RINT);
	for (int i = 0; i < 300; i++) {
		c.onDotClock(C62EMU_CLOCK_DCLK_256);
	}
	CHECK(l.asserted);
	c.reset();
	CHECK(!l.asserted);
}

// KS転送の受け口。チャンネルごとに、届いたデータの数と最後の値を覚える。
// onTick は、その回の転送より先に呼ばれるので、1ライン前に読んだデータが届く 
class KsProbe : public IKbusReceiver {
public:
	KsProbe() {
		clear();
	}
	void clear() {
		kick[0] = kick[1] = 0;
		last[0] = last[1] = 0;
	}
	void onTick(IKbus *kbus) override {
		for (int i = 0; i < 2; i++) {
			if ((kbus->signal() >> (i * KS_KBUSSIG_SHIFT_CH1)) & KBUS_SIG_KICK) {
				kick[i]++;
				last[i] = (u16)(kbus->fetch() >> (i * 16));
			}
		}
	}
	int kick[2];
	u16 last[2];
};

static void wrH(Core *c, u16 reg, u16 data)
{
	c->writeAR(0, reg);
	c->writeDR(1, data);
}

static u16 rdL(Core *c, u16 reg)
{
	c->writeAR(0, reg);
	return (c->readDR(0));
}

static void lines(Core *c, int n)
{
	for (int i = 0; i < n; i++) {
		c->onHsync();
	}
}

// KS: 2チャンネルの再生。終了のビットは読むと下りる。停止と再生を続けて書いても、先頭から始まる 
static void testKs()
{
	puts("ks");
	DummyRast rast;
	DummyReceiver kr;
	KsProbe ks;
	Core c(&rast, &kr, &ks);
	c.reset();

	// KRAM 100H-2FFH に、アドレスと同じ値を書く 
	wrL(&c, C6272_REG_KRAM_AWR, 0x100);
	wrH(&c, C6272_REG_KRAM_AWR, 1 << 2);
	for (u16 i = 0x100; i < 0x300; i++) {
		wrL(&c, C6272_REG_KRAM_DATA, i);
	}

	// #1は100H-107H、#2は200H-23FH。2Hに1回。終了アドレスのワードも読む 
	wrL(&c, C6272_REG_KS_START0, 1);
	wrL(&c, C6272_REG_KS_END0, 0x107);
	wrL(&c, C6272_REG_KS_START1, 2);
	wrL(&c, C6272_REG_KS_END1, 0x23f);
	(void)rdL(&c, C6272_REG_KS_STAT);
	wrL(&c, C6272_REG_KS_MODE, C6272_KS_MODE_READ_EN1 | C6272_KS_MODE_READ_EN2);

	// #1だけが終わる 
	lines(&c, 20);
	CHECK_EQ(ks.kick[0], 8);
	CHECK_EQ(ks.last[0], 0x107);
	CHECK(ks.kick[1] > 8);
	CHECK_EQ(rdL(&c, C6272_REG_KS_MODE), C6272_KS_MODE_READ_EN2);

	// 終了のビットは、1回目だけ読める 
	CHECK_EQ(rdL(&c, C6272_REG_KS_STAT), C6272_KS_STAT_END1);
	CHECK_EQ(rdL(&c, C6272_REG_KS_STAT), 0);

	// #2の再生中に、同じラインで止めて再生し直す。先頭の200Hから、また40H個届く 
	wrL(&c, C6272_REG_KS_MODE, 0);
	wrL(&c, C6272_REG_KS_MODE, C6272_KS_MODE_READ_EN2);
	lines(&c, 1);
	ks.clear();
	lines(&c, 1);
	CHECK_EQ(ks.kick[1], 1);
	CHECK_EQ(ks.last[1], 0x200);
	lines(&c, 200);
	CHECK_EQ(ks.kick[1], 0x40);
	CHECK_EQ(ks.last[1], 0x23f);
	CHECK_EQ(rdL(&c, C6272_REG_KS_STAT), C6272_KS_STAT_END2);

	// リングバッファ。最後のワードまで読んでから、抜けも重なりもなく先頭に戻る 
	wrL(&c, C6272_REG_KS_CR0, C6272_KS_CR_RING_BUF);
	wrL(&c, C6272_REG_KS_MODE, 0);
	ks.clear();
	wrL(&c, C6272_REG_KS_MODE, C6272_KS_MODE_READ_EN1);
	for (int i = 0; i < 20; i++) {
		lines(&c, 2);
		CHECK_EQ(ks.last[0], 0x100 + (i % 8));
	}
	CHECK_EQ(ks.kick[0], 20);
	wrL(&c, C6272_REG_KS_MODE, 0);
	wrL(&c, C6272_REG_KS_CR0, 0);

	// 有効なまま書き直しただけでは、先頭に戻らない 
	wrL(&c, C6272_REG_KS_MODE, C6272_KS_MODE_READ_EN2);
	lines(&c, 9);
	wrL(&c, C6272_REG_KS_MODE, C6272_KS_MODE_READ_EN2);
	lines(&c, 4);
	CHECK(ks.last[1] > 0x203);
}

int main()
{
	testRegister();
	testCoreRaster();
	testAttach();
	testKs();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
