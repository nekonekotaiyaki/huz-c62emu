//--------------------------------------------------------------------------------------------------
// File		: test_c6273.cpp
// Desc		: HuC6273 の割り込み出力のテスト
//			: Interrupt status のビットはマスクに関わらず立つ。割り込みを出すのは、Interrupt mask で
//			: 1を書いたビットだけ。Interrupt clear に1を書いたビットが、status から下りる
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/c6273/c6273_core.h"
#include "emu/c6273/c6273_reg.h"
#include "emu/c6273/c6273_TE_clip.h"
#include "emu/c6273/c6273_TE_cop_light.h"
#include "emu/c6273/c6273_TE_cop_mtx.h"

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
	void latchRaster(s32 line, s32 shiftX) override { lastShiftX = shiftX; }
	s32 lastShiftX = 0;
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

// 水平のずらし。EHBと、VCEの表示が始まるドットの差。HTIMは次のHSYNCから有効 
static void testShiftX()
{
	puts("horizontal shift");
	static const struct {
		u32 clock;
		u16 ehb;
		s32 shift;
	} T[] = {
		{ 341, 61, 0 }, { 341, 71, 10 }, { 341, 41, -20 },
		{ 455, 82, 0 }, { 455, 103, 21 },
	};
	for (const auto &t : T) {
		DummyRast r;
		Core c(&r);
		c.reset();
		c.onDotClock(t.clock);
		c.onHsync();
		s32 before = r.lastShiftX;
		c.writeReg(C6273_REG_HTIM, (u16)(((t.ehb + 256) << 7) | t.ehb));
		CHECK_EQ(r.lastShiftX, before);
		c.onDotClock(t.clock);
		c.onHsync();
		CHECK_EQ(r.lastShiftX, t.shift);
	}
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

static void testPerspective()
{
	puts("perspective near the eye");
	TERegister reg;
	TECopCore core;
	TECopMtx mtx(&reg, &core);

	// 視点のすぐ近くの頂点。x = -104/128、y = -310/128、z = 96/128、W = 30/128 なので、
	// y/W は約 -10.3 で、論理領域（-7.0 以上 8.0 未満）の外。32bit で計算すると、あふれて領域の中に見えてしまう 
	s16 m[16] = {
		0, 0, 0, -104,
		0, 0, 0, -310,
		0, 0, 0, 96,
		0, 0, 0, 30
	};
	reg.writeObjectMtx(m);
	const VEC3 in = { 0, 0, 0 };
	VEC4 out;
	mtx.transformVertex(out, in);
	CHECK((out[0] <= -113595) && (out[0] >= -113597));
	CHECK((out[1] <= -338602) && (out[1] >= -338604));
	CHECK((out[2] >= 104856) && (out[2] <= 104858));
	CHECK_EQ(out[3], (1 << 30) / 30);

	// W が 0 以下なら、1/W は 0（リジェクトの印）
	m[15] = 0;
	reg.writeObjectMtx(m);
	mtx.transformVertex(out, in);
	CHECK_EQ(out[3], 0);
}

// PE I-C mask registerだけが意味を持つPE 
class DummyPE : public IPEBus {
public:
	u16 icMask() override { return (0x0f1f); }		// C=5bit、I=bit8〜11 
	u16 flashIc() override { return (0); }
	u16 clearZ() override { return (0); }
	u16 clearColor() override { return (0); }
	u16 clearMask() override { return (0); }
	u16 control() override { return (0); }
	u16 mask() override { return (0); }
	u16 target() override { return (0); }
	u16 textureSelect() override { return (0); }
	u16 clearTexture() override { return (0); }
	u16 cwtXOffset() override { return (0); }
	u16 cwtYOffset() override { return (0); }
	u16 overlayLut(u32 index) override { return (0); }
	u16 packColor(u16 color, u16 icMask) override { return (color); }
	u16 unpackColor(u16 value, u16 icMask) override { return (value); }
	void consumeClocks(PEClockKind kind, u32 clocks) override { }
};

static void testZClip()
{
	puts("z clip");
	typedef IAurRasterizer::VERTEX VERTEX;
	const s16 st[4] = { 128, 128, -128, 128 };
	const u16 cr = C6273_TE_CR_ICM;
	const u16 none = C62EMU_AUR_LIGHT_NONE;
	DummyPE pe;
	TEClip clip;
	clip.attachPE(&pe);
	VERTEX out[C6273_TE_CLIP_TRIANGLE_MAX][3];

	// 全部が範囲の中なら、そのまま 
	const VERTEX in[3] = {
		{ 0, 0x4000, -0x4000, 0x8000, 0, 0, none, 0x201, 0 },
		{ 0, 0, 0, 0x8000, 0, 0, none, 0x402, 0 },
		{ 0x4000, 0, -0x7fff, 0x8000, 0, 0, none, 0x603, 0 }
	};
	CHECK_EQ(clip.clipTriangle(out, in, st, cr), 1);
	CHECK((out[0][0].C == 0x201) && (out[0][1].C == 0x402) && (out[0][2].C == 0x603));

	// 頂点1がスクリーン面より手前。四角形になり、三角形2つに分かれる。切った点は辺の真ん中 
	VERTEX v[3] = { in[0], in[1], in[2] };
	v[1].z = 0x4000;
	v[1].rw = 0x10000;
	v[2].z = -0x4000;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 2);
	CHECK((out[0][0].x == 0) && (out[0][0].y == 0x4000));
	CHECK((out[0][1].x == 0) && (out[0][1].y == 0x2000) && (out[0][1].z == 0) && (out[0][1].rw == 0xc000));
	CHECK((out[0][2].x == 0x2000) && (out[0][2].y == 0) && (out[0][2].z == 0));
	CHECK((out[1][2].x == 0x4000) && (out[1][2].z == -0x4000));

	// Cは最後の頂点のもの、Iは補間（2と4の間で3、6と4の間で5）
	CHECK((out[0][0].C == 0x203) && (out[0][1].C == 0x303) && (out[0][2].C == 0x503));
	CHECK((out[0][1].I == none) && (out[1][2].C == 0x603));

	// Iの小数部。2と5の間は3.5。ICM=0なら、最後の頂点の色をそのまま使う 
	v[1].C = 0x502;
	clip.clipTriangle(out, v, st, cr);
	CHECK((out[0][1].C == 0x303) && (out[0][1].I == (none | 0x4000)));
	clip.clipTriangle(out, v, st, 0);
	CHECK((out[0][0].C == 0x603) && (out[0][1].C == 0x603) && (out[0][2].C == 0x603));

	// テクスチャ。u、vは透視補正をする（1/Wが 1.0 と 2.0 の真ん中なので、2/3 の位置）
	for (u32 i = 0; i < 3; i++) {
		v[i].tex = 1;
		v[i].u = 0;
	}
	v[1].u = 96 << 8;
	clip.clipTriangle(out, v, st, cr);
	CHECK_EQ(out[0][1].u, 64 << 8);

	// 2頂点が手前なら、三角形のまま小さくなる。全部が手前、全部が奥なら、描かない 
	v[0].z = 0x4000;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 1);
	v[2].z = 1;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 0);
	v[0].z = v[1].z = v[2].z = -0x8000;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 0);

	// 手前と奥の両方にはみ出すと、三角形3つまで。Zは必ず範囲に入る 
	v[0].z = 0x4000;
	v[1].z = -0x4000;
	v[2].z = -0xc000;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 3);
	for (u32 i = 0; i < 9; i++) {
		CHECK((out[i / 3][i % 3].z <= 0) && (out[i / 3][i % 3].z >= -0x7fff));
	}

	// 論理領域の外の頂点が1つでもあれば、切らずに全部捨てる（Zは7.0まで、xは8.0未満）。1/W = 0 も同じ 
	v[0].z = 7 * 0x8000;
	CHECK(clip.clipTriangle(out, v, st, cr) != 0);
	v[0].z++;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 0);
	v[0].z = 0;
	v[0].x = 8 * 0x8000;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 0);
	CHECK(clip.clipTriangle(out, v, st, cr | C6273_TE_CR_SOVF) != 0);
	v[0].x = 0;
	v[0].rw = 0;
	CHECK_EQ(clip.clipTriangle(out, v, st, cr), 0);

	// 線分。はみ出した端だけが短くなる 
	VERTEX seg[2] = { in[0], in[2] };
	seg[0].z = 0x4000;
	seg[1].z = -0x4000;
	VERTEX cut[2];
	CHECK(clip.clipLine(cut, seg, st, cr));
	CHECK((cut[0].x == 0x2000) && (cut[0].y == 0x2000) && (cut[0].z == 0) && (cut[0].C == 0x403));
	CHECK((cut[1].x == 0x4000) && (cut[1].z == -0x4000));
	seg[1].z = -0xc000;
	CHECK(clip.clipLine(cut, seg, st, cr));
	CHECK((cut[0].z == 0) && (cut[1].z == -0x7fff) && (cut[0].x < cut[1].x));
	seg[0].z = -0x4000;
	CHECK(clip.clipLine(cut, seg, st, cr));
	CHECK((cut[0].x == 0) && (cut[1].z == -0x7fff));
	seg[0].z = -0x9000;
	CHECK(!clip.clipLine(cut, seg, st, cr));
}

// 頂点の途中で終わるストリップの次に、正しいストリップを送る。前の残りが、次の頂点に混ざってはいけない 
static void testBrokenStrip()
{
	puts("strip after a broken strip");
	class CountRast : public DummyRast {
	public:
		u32 drawTriangle(const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) override {
			count++;
			return (0);
		}
		u32 count = 0;
	};
	static const u16 command[] = {
		0x8011, 128, 0, 0, 0, 0, 128, 0, 0, 0, 0, 0, 0, 0, 0, 0, 128,	// object matrix
		0x8705, 0, 0, 255, 239,			// clip
		0x8805, 128, 128, (u16)-128, 120,	// window
		0x1505, 1, 2, 3, 4,											// テクスチャ、頂点法線。1頂点は8ワードなのに、4ワードしかない 
		0x180a, 0, 0, 0, 1000, 0, 0, 0, 1000, 0,						// default color。3頂点 
	};
	CountRast r;
	Core c(&r);
	c.reset();
	c.writeReg(C6273_REG_MSTAT, C6273_MSTAT_SEL | C6273_MSTAT_NTRM);
	for (u16 word : command) {
		c.writeReg(C6273_REG_CFIFO, word);
		c.onClock(2730);
	}
	CHECK_EQ(r.count, 1);
}

// 1秒に描ける三角形の数を測る。コマンドマクロで、32画素の三角形のストリップを流し続ける 
//   step : 1度に渡す時間（クロック）
static u32 MeasureTriangles(u32 step)
{
	class CountRast : public DummyRast {
	public:
		u32 drawTriangle(const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr, u16 meshPattern) override {
			count++;
			return (32);
		}
		u32 count = 0;
	};
	const u32 LINE = 2730;				// 1ライン 
	const u32 LINES = 15734 / 4;		// 0.25秒 
	const u32 VERTICES = 31;
	const u32 STRIPS = 100;

	CountRast r;
	Core c(&r);
	c.reset();
	c.writeReg(C6273_REG_MSTAT, C6273_MSTAT_SEL | C6273_MSTAT_NTRM);
	static const u16 setup[] = {
		0x8011, 128, 0, 0, 0, 0, 128, 0, 0, 0, 0, 0, 0, 0, 0, 0, 128,	// object matrix
		0x8705, 0, 0, 255, 239,			// clip
		0x8805, 128, 128, (u16)-128, 120,	// window
		0x8602, 0x0131,		// TE control 
	};
	for (u16 word : setup) {
		c.writeReg(C6273_REG_CFIFO, word);
		c.onClock(LINE);
	}

	// [u v x y z nx ny nz]
	u32 at = 0;
	c.writeReg(C6273_REG_CMTBK, 1);
	for (u32 i = 0; i < STRIPS; i++) {
		c.texPacked()->writeMem(at++ * 2, 0x1500 | (VERTICES * 8 + 1));
		for (u32 j = 0; j < VERTICES * 8; j++) {
			u32 v = j / 8;
			c.texPacked()->writeMem(at++ * 2, (u16)(((j % 8) == 2) ? (v * 200) : (((j % 8) == 3) ? ((v & 1) * 2000) : 0)));
		}
	}
	c.writeReg(C6273_REG_CMTSA, 0);
	r.count = 0;
	for (u32 i = 0; i < LINES; i++) {
		if ((c.readReg(C6273_REG_MSTAT) & C6273_MSTAT_CMBSY) == 0) {
			c.writeReg(C6273_REG_CMTCNT, (u16)(at * 2));
		}
		for (u32 j = 0; j < LINE; j += step) {
			c.onClock(((LINE - j) < step) ? (LINE - j) : step);
		}
	}
	return (r.count * 4);
}

static void testThroughput()
{
	puts("triangles per second");
	u32 line = MeasureTriangles(2730);	// 1ラインごとに渡す（実際の使われ方）
	u32 clock = MeasureTriangles(1);	// 1クロックごとに渡す（マスタークロックでの動作）
	printf("  line %u, master clock %u\n", line, clock);
	CHECK((clock > 90000) && (clock < 100000));		// カタログスペックの約10万 
	CHECK((line > clock - clock / 100) && (line < clock + clock / 100));
}

int main()
{
	testMask();
	testClear();
	testRasterHit();
	testShiftX();
	testAttach();
	testWriteWhileSprite();
	testLight();
	testPerspective();
	testZClip();
	testBrokenStrip();
	testThroughput();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
