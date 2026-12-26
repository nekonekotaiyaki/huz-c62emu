//--------------------------------------------------------------------------------------------------
// File		: test_c6273.cpp
// Desc		: HuC6273 の割り込み出力のテスト
//			: Interrupt status のビットはマスクに関わらず立つ。割り込みを出すのは、Interrupt mask で
//			: 1を書いたビットだけ。Interrupt clear に1を書いたビットが、status から下りる
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/c6273/c6273_core.h"
#include "emu/c6273/c6273_reg.h"
#include "emu/c6273/c6273_TE_cop_light.h"

using namespace c62emu;
using namespace c62emu::c6273;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// 何も描かないラスタライザー 
class DummyRast : public IAurRasterizer {
public:
	s32 dispatch() override { return (0); }
	u32 drawTriangle(const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) override { return (0); }
	u32 drawLine(const VERTEX v[2], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) override { return (0); }
	void swap(u16 dpctl, u16 peControl, u16 icMask, u16 clearZ, u16 clearColor, u16 clearMask,
		u16 clearTexture, u16 cwtXOffset, u16 cwtYOffset, u16 frameControl, s32 shiftY) override { }
	void attachPE(IPEBus *pe) override { }
	void attachTexture(ITextureSource *t) override { }
	void onTextureWrite(u32 bank) override { }
	void latchRaster(s32 line) override { }
	void readPixel(u16 x, u16 y) override { }
	void pushReadValue(u16 value) override { }
	bool hasReadBack() override { return (false); }
	bool pullReadBack(u16 *value) override { return (false); }
	s32 copyDisplay() override { return (-1); }
	bool copyDone(s32 ticket) override { return (true); }
	bool fetchCopy(s32 ticket, u16 *out) override { return (false); }
	u32 drawSprites(const SPRITE *sprites, u32 count, const SPRITE_ROW *rows, u32 rowCount,
		const SPRITE_WINDOW &window) override { return (0); }
	void fillBuffer(u16 left, u16 top, u16 right, u16 bottom, u16 d, u16 z) override { }
	void putImage(u16 left, u16 top, u16 right, u16 bottom, const u16 *data, u32 words,
		bool withZ, u16 defaultZ) override { }
};

class LineProbe : public IIrqLine {
public:
	LineProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

static void testMask()
{
	puts("mask and status");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	c.reset();
	c.writeReg(C6273_REG_ICLR, 0xffff);		// ISTATはリセットで決まらないので、ソフトが消す（SDKのライブラリと同じ） 
	c.setIrqLine(&l);
	CHECK(!l.asserted);

	// マスク（IMSK）はリセット後0。ステータスは立つが、割り込みは出ない 
	CHECK_EQ(c.readReg(C6273_REG_IMSK), 0);
	c.onHsync();
	CHECK((c.readReg(C6273_REG_ISTAT) & C6273_INT_HSY) != 0);
	CHECK(!l.asserted);

	// 許可すると、すぐに出る（ステータスは立ったまま）
	c.writeReg(C6273_REG_IMSK, C6273_INT_HSY);
	CHECK(l.asserted);

	// 別のビットを許可しても、立っていなければ変わらない。許可を外すと下がる 
	c.writeReg(C6273_REG_IMSK, C6273_INT_HSY | C6273_INT_VSY);
	CHECK(l.asserted);
	c.writeReg(C6273_REG_IMSK, C6273_INT_VSY);
	CHECK(!l.asserted);
	CHECK((c.readReg(C6273_REG_ISTAT) & C6273_INT_HSY) != 0);

	// bit0 は使わない（書いても0） 
	c.writeReg(C6273_REG_IMSK, 0xffff);
	CHECK_EQ(c.readReg(C6273_REG_IMSK), 0xfffe);
}

static void testClear()
{
	puts("clear");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	c.reset();
	c.setIrqLine(&l);
	c.writeReg(C6273_REG_IMSK, C6273_INT_HSY | C6273_INT_VSY);

	// VSYNC と HSYNC。片方をクリアしても、もう片方が残れば出し続ける 
	c.onVsync();
	CHECK(l.asserted);
	CHECK((c.readReg(C6273_REG_ISTAT) & C6273_INT_VSY) != 0);
	c.onHsync();
	int n = l.calls;
	c.writeReg(C6273_REG_ICLR, C6273_INT_VSY);
	CHECK(l.asserted);
	CHECK_EQ(l.calls, n);
	CHECK((c.readReg(C6273_REG_ISTAT) & C6273_INT_VSY) == 0);
	CHECK((c.readReg(C6273_REG_ISTAT) & C6273_INT_HSY) != 0);

	// 全部クリアすると下がる。ICLR 自体は読むと0 
	c.writeReg(C6273_REG_ICLR, C6273_INT_HSY);
	CHECK(!l.asserted);
	CHECK_EQ(c.readReg(C6273_REG_ICLR), 0);

	// クリアしたあと、また要因が起きれば、また出る 
	c.onHsync();
	CHECK(l.asserted);

	// 許可されていないビットのクリアは、割り込みに関係しない 
	c.writeReg(C6273_REG_ICLR, C6273_INT_VSY);
	CHECK(l.asserted);
}

static void testRasterHit()
{
	puts("raster hit");
	DummyRast r;
	Core c(&r);
	LineProbe l;
	c.reset();
	c.setIrqLine(&l);
	c.writeReg(C6273_REG_IMSK, C6273_INT_RHIT);
	c.writeReg(C6273_REG_ICLR, 0xffff);
	c.onVsync();
	c.writeReg(C6273_REG_ICLR, 0xffff);
	CHECK(!l.asserted);

	// ラスター3で一致する。2ラスターでは出ない 
	c.writeReg(C6273_REG_RHIT, 3);
	c.onHsync();
	c.onHsync();
	CHECK(!l.asserted);
	c.onHsync();
	CHECK(l.asserted);
	CHECK((c.readReg(C6273_REG_ISTAT) & C6273_INT_RHIT) != 0);
	c.writeReg(C6273_REG_ICLR, C6273_INT_RHIT);
	CHECK(!l.asserted);
}

static void testAttach()
{
	puts("attach");
	DummyRast r;
	Core c(&r);
	c.reset();
	c.writeReg(C6273_REG_IMSK, C6273_INT_HSY);
	c.onHsync();
	CHECK(c.isIrqAsserted());

	// つないだ時点の状態がすぐ伝わる 
	LineProbe l;
	c.setIrqLine(&l);
	CHECK(l.asserted);
	CHECK_EQ(l.calls, 1);

	// 外したあとは呼ばれない。要求線なしでも動く 
	c.setIrqLine(nullptr);
	int n = l.calls;
	c.writeReg(C6273_REG_ICLR, C6273_INT_HSY);
	c.onHsync();
	CHECK_EQ(l.calls, n);

	// リセットで下がる（マスクもステータスも初期値） 
	c.setIrqLine(&l);
	CHECK(l.asserted);
	c.reset();
	CHECK(!l.asserted);
}

// スプライトの動作中に、テクスチャバッファへ書いても、書き込みが消えない 
static void testWriteWhileSprite()
{
	puts("texture buffer write while sprite is busy");
	DummyRast r;
	Core c(&r);
	c.reset();

	// バンク15の先頭に、SCTを1つ置く（Fnc 1、64x64） 
	const u16 sct[6] = { 0x1000, 0x0000, 0x0000, 0x0000, 0x3f3f, 0x0000 };
	c.writeReg(C6273_REG_CMTBK, 15);
	for (u32 i = 0; i < 6; i++) {
		c.writeToTBuff(true, i * 2, sct[i]);
	}
	c.writeReg(C6273_REG_SCTAH, 15 << 3);
	c.writeReg(C6273_REG_SPCTL, 1);
	CHECK((c.readReg(C6273_REG_MSTAT) & C6273_MSTAT_SBSY) != 0);

	c.writeToTBuff(true, 4, 0x1234);
	c.writeToTBuff(false, 0x8000, 0x0156);
	CHECK((c.readReg(C6273_REG_MSTAT) & C6273_MSTAT_SBSY) != 0);
	CHECK_EQ(c.readFromTBuff(true, 4), 0x1234);
	CHECK_EQ(c.readFromTBuff(false, 0x8000), 0x0156);
}

static void testLight()
{
	puts("light vector");
	TERegister reg;
	TECopCore core;
	TECopLight light(&reg, &core);

	// 環境光 0.25、ライト1の拡散反射 0.5、鏡面反射 0.25。ライト2は使わない 
	s16 coef[5] = { 0x2000, 0x4000, 0, 0x2000, 0 };
	s16 off[3] = { 0, 0, 0 };
	reg.writeLightCoef(coef);
	reg.writeLight2Vec(off);

	// ライトベクタは、光源のある向き。(0,0,+1)は、視点の側から照らす 
	s16 front[3] = { 0, 0, 0x7fff };
	reg.writeLight1Vec(front);
	const VEC3 toViewer = { 0, 0, 0x7fff };
	const VEC3 away = { 0, 0, -0x7fff };
	const VEC3 up = { 0, 0x7fff, 0 };
	CHECK(light.lighting(toViewer, false) >= 0x5ff0);
	CHECK_EQ(light.lighting(away, false), 0x2000);
	CHECK_EQ(light.lighting(up, false), 0x2000);

	// 鏡面反射も、同じ向き。光源と視点のあいだを向く面で、いちばん強い 
	CHECK(light.lighting(toViewer, true) >= 0x7f00);
	CHECK_EQ(light.lighting(away, true), 0x2000);

	// 上から照らすと、上を向いた面だけが明るい 
	s16 top[3] = { 0, 0x7fff, 0 };
	reg.writeLight1Vec(top);
	const VEC3 down = { 0, -0x7fff, 0 };
	CHECK(light.lighting(up, false) >= 0x5ff0);
	CHECK_EQ(light.lighting(down, false), 0x2000);
}

int main()
{
	testMask();
	testClear();
	testRasterHit();
	testAttach();
	testWriteWhileSprite();
	testLight();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
