//--------------------------------------------------------------------------------------------------
// File		: test_c6270.cpp
// Desc		: HuC6270 の割り込み出力とSR読み出しのテスト
//			: フラグは許可に関係なく立ち、許可ビットは割り込み出力だけに効く。SRを読むとフラグはクリアされる
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/c6270/c6270_core.h"
#include "emu/c6270/c6270_reg.h"

using namespace c62emu;
using namespace c62emu::c6270;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// ラスターを受けるだけ
class DummyRast : public ISupRasterizer {
public:
	s32 dispatch() override { return (0); }
	void latchSpriteLine(s32 raster, const u16 *lineBuff) override { }
	void latchBgLine(s32 raster, const u32 *lineBuff) override { left = (s32)lineBuff[55]; }
	s32 left = 0;	// 表示を始める位置 
};

// 要求線の状態を覚える
class LineProbe : public IIrqLine {
public:
	LineProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

static void wr(Core *c, u16 reg, u16 data)
{
	c->writeAR(0, reg);
	c->writeDR(0, data);
}

// 1ラスターずつ進める。条件が真になるか、2フレームぶん進めたら止める 
static void runLines(Core *c, int lines)
{
	for (int i = 0; i < lines; i++) {
		c->onDotClock(1024);	// 1ラスターより長い。ループで1ラスターだけ進む（残りは次へ持ち越し）
	}
}

// 割り込みが出るまで進める。進めたラスター数を返す。出なければ -1
static int runUntilIrq(Core *c, LineProbe *l, int maxLines)
{
	for (int i = 0; i < maxLines; i++) {
		if (l->asserted) {
			return (i);
		}
		c->onDotClock(1024);
	}
	return (l->asserted ? maxLines : -1);
}

#define	FRAME_LINES		(600)	// 1フレームより十分長い 

// リセットして、画面のタイミングを決める（5MHz、256x240）。レジスタはリセットで決まらないので、プログラムが書くもの 
static void setup(Core *c)
{
	c->reset();
	wr(c, C6270_REG_MWR, 0x7 << 4);
	wr(c, C6270_REG_HSR, 0x0202);
	wr(c, C6270_REG_HDR, 0x041f);
	wr(c, C6270_REG_VPR, 0x1102);
	wr(c, C6270_REG_VDR, 0x00ef);
	wr(c, C6270_REG_VCR, 0x0002);
	wr(c, C6270_REG_RCR, 0);
}

static void testReset()
{
	puts("reset");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	c.setIrqLine(&l);
	c.reset();
	CHECK(!l.asserted);
	CHECK_EQ(c.readSR(0) & C6270_SR_MASK_FLAGS, 0);
}

static void testVblank()
{
	puts("vblank flag and irq");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	setup(&c);
	c.setIrqLine(&l);
	wr(&c, C6270_REG_CR, 0);					// 許可なし
	wr(&c, C6270_REG_DCR, 0);
	CHECK(!l.asserted);

	// 許可がなくても、フラグは立つ。割り込みは出ない 
	runLines(&c, FRAME_LINES);
	CHECK(!l.asserted);
	u16 sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_VD) != 0);

	// 読むとクリアされる
	CHECK_EQ(c.readSR(0) & C6270_SR_MASK_FLAGS, 0);

	// 許可すると、次の垂直帰線期間で割り込みが出る
	wr(&c, C6270_REG_CR, C6270_CR_IE_MASK_VC);
	CHECK(!l.asserted);
	CHECK(runUntilIrq(&c, &l, FRAME_LINES) >= 0);
	CHECK((c.readSR(1) & C6270_SR_MASK_FLAGS) == 0);	// part 1 は0で、何もしない
	CHECK(l.asserted);

	// SRを読むと、フラグがクリアされて割り込みが下がる
	sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_VD) != 0);
	CHECK(!l.asserted);
	CHECK_EQ(c.readSR(0) & C6270_SR_MASK_VD, 0);
}

// 垂直同期までに表示期間が終わらない設定でも、VDは1フレームに1回だけ起きる 
static void testVblankLongDisplay()
{
	puts("vblank with too long display");
	static const u16 VDW[] = { 0x00ff, 0x00ef };	// 収まらない、収まる 
	for (int i = 0; i < 2; i++) {
		DummyRast r;
		Core c(&r);
		LineProbe l;
		setup(&c);
		c.setIrqLine(&l);
		wr(&c, C6270_REG_VPR, 0x1002);
		wr(&c, C6270_REG_VDR, VDW[i]);
		wr(&c, C6270_REG_CR, C6270_CR_IE_MASK_VC);

		int count = 0;
		for (int frame = 0; frame < 12; frame++) {
			c.onVsync();
			for (int line = 0; line < 263; line++) {
				if (l.asserted) {
					c.readSR(0);
					count += (frame >= 2) ? 1 : 0;	// 最初の2フレームは、設定が落ち着くまで数えない 
				}
				c.onDotClock(341);	// VCEの1ライン。残りは、水平同期で打ち切られる 
				c.onHsync();
			}
		}
		CHECK_EQ(count, 10);
	}
}

// 表示を始める位置。HSW、HDSと、ドットクロックで決まる 
static void testDisplayLeft()
{
	puts("display left");
	static const struct {
		u32 clock;
		u16 hsr;
		s32 left;
	} T[] = {
		{ 341, 0x0202, 0 }, { 341, 0x0302, 8 }, { 341, 0x0201, -8 },
		{ 455, 0x0303, -6 }, { 455, 0x0503, 10 },
	};
	for (const auto &t : T) {
		DummyRast r;
		Core c(&r);
		setup(&c);
		wr(&c, C6270_REG_HSR, t.hsr);
		for (int line = 0; line < 526; line++) {
			c.onDotClock(t.clock);
			c.onHsync();
		}
		CHECK_EQ(r.left, t.left);
	}
}

static void testEnableAfterFlag()
{
	puts("enable after flag");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	setup(&c);
	c.setIrqLine(&l);
	wr(&c, C6270_REG_CR, 0);
	wr(&c, C6270_REG_DCR, 0);
	runLines(&c, FRAME_LINES);
	CHECK(!l.asserted);

	// フラグが立ったままで許可すると、すぐに割り込みが出る。許可を外すと下がる（フラグは残る）
	wr(&c, C6270_REG_CR, C6270_CR_IE_MASK_VC);
	CHECK(l.asserted);
	wr(&c, C6270_REG_CR, 0);
	CHECK(!l.asserted);
	CHECK((c.readSR(0) & C6270_SR_MASK_VD) != 0);
}

static void testRaster()
{
	puts("raster");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	setup(&c);
	c.setIrqLine(&l);
	wr(&c, C6270_REG_DCR, 0);
	wr(&c, C6270_REG_RCR, 0x80);
	wr(&c, C6270_REG_CR, C6270_CR_IE_MASK_RC);
	CHECK(runUntilIrq(&c, &l, FRAME_LINES) >= 0);
	u16 sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_RR) != 0);
	CHECK(!l.asserted);

	// VC は許可していないので、垂直帰線のフラグが立っても出ない 
	runLines(&c, FRAME_LINES);
	CHECK((c.readSR(0) & C6270_SR_MASK_VD) != 0);
}

static void testDma()
{
	puts("dma flags");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	setup(&c);
	c.setIrqLine(&l);
	wr(&c, C6270_REG_CR, 0);

	// VRAM-SATB: DSC がなくてもフラグは立つ。割り込みは出ない 
	wr(&c, C6270_REG_DCR, 0);
	wr(&c, C6270_REG_DDSSR, 0x7F00);
	runLines(&c, FRAME_LINES);
	CHECK(!l.asserted);
	u16 sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_DS) != 0);

	// DSC があれば出る 
	wr(&c, C6270_REG_DCR, C6270_DCR_MASK_DSC);
	wr(&c, C6270_REG_DDSSR, 0x7F00);
	CHECK(runUntilIrq(&c, &l, FRAME_LINES) >= 0);
	sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_DS) != 0);
	CHECK(!l.asserted);

	// VRAM-VRAM: 同じ 
	wr(&c, C6270_REG_DCR, 0);
	wr(&c, C6270_REG_SOUR, 0x1000);
	wr(&c, C6270_REG_DESR, 0x2000);
	wr(&c, C6270_REG_LENR, 0x000F);
	runLines(&c, FRAME_LINES);
	CHECK(!l.asserted);
	sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_DV) != 0);

	wr(&c, C6270_REG_DCR, C6270_DCR_MASK_DVC);
	wr(&c, C6270_REG_LENR, 0x000F);
	CHECK(runUntilIrq(&c, &l, FRAME_LINES) >= 0);
	sr = c.readSR(0);
	CHECK((sr & C6270_SR_MASK_DV) != 0);
	CHECK(!l.asserted);
}

static void testLineAttach()
{
	puts("attach");
	DummyRast r;
	Core c(&r);
	setup(&c);
	wr(&c, C6270_REG_DCR, 0);
	wr(&c, C6270_REG_CR, C6270_CR_IE_MASK_VC);

	// 要求線なしでも動く 
	runLines(&c, FRAME_LINES);

	// つないだ時点の状態がすぐ伝わる 
	LineProbe l;
	c.setIrqLine(&l);
	CHECK(l.asserted);
	CHECK_EQ(l.calls, 1);
	(void)c.readSR(0);
	CHECK(!l.asserted);

	// 外したあとは呼ばれない 
	c.setIrqLine(nullptr);
	int n = l.calls;
	runLines(&c, FRAME_LINES);
	CHECK_EQ(l.calls, n);
}

int main()
{
	testReset();
	testVblank();
	testVblankLongDisplay();
	testDisplayLeft();
	testEnableAfterFlag();
	testRaster();
	testDma();
	testLineAttach();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
