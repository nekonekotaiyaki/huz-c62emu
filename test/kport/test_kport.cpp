//--------------------------------------------------------------------------------------------------
// File		: test_kport.cpp
// Desc		: K-PORT の単体テスト（FXGABOAD.WRI 2.5から）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/kport/kport_core.h"
#include "emu/bus/bus_core.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// パッドとマウスの定義ごとに、押されているボタンと、マウスの移動量を持つ入力 
class InputProbe : public IInput {
public:
	InputProbe() {
		for (int i = 0; i < 12; i++) { down[i] = 0; mdown[i] = 0; mx[i] = my[i] = 0; }
		calls = 0;
		mouseCalls = 0;
		lastPad = -1;
	}
	s32 init() override { return (0); }
	void shutdown() override { }
	bool isPadButtonDown(s32 padId, s32 button) override {
		calls++;
		lastPad = padId;
		if (padId < 0 || padId > 11) return (false);
		return ((down[padId] >> button) & 1) != 0;
	}
	bool isMouseButtonDown(s32 mouseId, s32 button) override {
		calls++;
		if (mouseId < 0 || mouseId > 11) return (false);
		return ((mdown[mouseId] >> button) & 1) != 0;
	}
	void getMouseDelta(s32 mouseId, s32 *dx, s32 *dy) override {
		mouseCalls++;
		*dx = mx[mouseId];
		*dy = my[mouseId];
		mx[mouseId] = 0;			// 読んだらクリア（IInput の約束） 
		my[mouseId] = 0;
	}
	void updateJoystickStatus(bool connected) override { }
	u32 down[12];		// パッドのボタン（ビット位置は C62EMU_KP_*） 
	u32 mdown[12];		// マウスのボタン（ビット位置は C62EMU_KP_MOUSE_*） 
	s32 mx[12], my[12];
	int calls, mouseCalls;
	int lastPad;
};

// 要求線の状態を受けるだけ 
class LineProbe : public IIrqLine {
public:
	LineProbe() : asserted(false), calls(0) { }
	void setIrq(bool a) override { asserted = a; calls++; }
	bool asserted;
	int calls;
};

#define	BIT(id)		(1u << (id))
#define	REG_CRSR0	(KPORT_REG_CRSR)
#define	REG_DL0		(KPORT_REG_DL)
#define	REG_DH0		(KPORT_REG_DH)
#define	REG_CRSR1	(KPORT_REG_PER_PORT + KPORT_REG_CRSR)
#define	REG_DL1		(KPORT_REG_PER_PORT + KPORT_REG_DL)
#define	REG_DH1		(KPORT_REG_PER_PORT + KPORT_REG_DH)
#define	CR_READ		(KPORT_CR_IOS | KPORT_CR_TRG)

static void testReset()
{
	puts("reset");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	for (u32 i = 0; i < 6; i++) {
		CHECK_EQ(c.readReg(i), 0);
	}
	CHECK_EQ(c.readReg(6), 0);			// 範囲外 
	c.writeReg(6, 0xFFFF);
	CHECK_EQ(in.calls, 0);				// 読みにいかない 
}

static void testIds()
{
	puts("ids");
	// パッドの資料のビット位置 
	CHECK_EQ(C62EMU_KP_B1, 0);
	CHECK_EQ(C62EMU_KP_B6, 5);
	CHECK_EQ(C62EMU_KP_SEL, 6);
	CHECK_EQ(C62EMU_KP_RUN, 7);
	CHECK_EQ(C62EMU_KP_U, 8);
	CHECK_EQ(C62EMU_KP_R, 9);
	CHECK_EQ(C62EMU_KP_D, 10);
	CHECK_EQ(C62EMU_KP_L, 11);
	CHECK_EQ(C62EMU_KP_MODE1, 12);
	CHECK_EQ(C62EMU_KP_MODE2, 14);
	// 入力定義の数は、口ごとに6個 × 2口 
	CHECK_EQ(C62EMU_KP_PAD_MAX, KPORT_TAP_MAX * KPORT_PORT_COUNT);
	CHECK_EQ(C62EMU_KP_MOUSE_MAX, KPORT_TAP_MAX * KPORT_PORT_COUNT);
}

static void testTransfer()
{
	puts("transfer");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	c.setDevice(0, KPORT_DEV_PAD, 0);
	c.setDevice(1, KPORT_DEV_PAD, 7);

	// 何も押していない。シグネチャだけ 
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_END | KPORT_SR_IOS);	// TRG は0（すぐ終わる） 
	CHECK_EQ(c.readReg(REG_DH0), 0xF000);
	CHECK_EQ(c.readReg(REG_DL0), 0x0000);
	CHECK_EQ(c.readReg(REG_CRSR0) & KPORT_SR_END, 0);			// DL を読んだらクリア 

	// 押したボタンが、ビットに出る。ポート #1 は、padId 7 
	in.down[0] = BIT(C62EMU_KP_B1) | BIT(C62EMU_KP_RUN) | BIT(C62EMU_KP_L) | BIT(C62EMU_KP_MODE2);
	in.down[7] = BIT(C62EMU_KP_U) | BIT(C62EMU_KP_SEL) | BIT(C62EMU_KP_MODE1);
	c.writeReg(REG_CRSR0, CR_READ);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), 0x4000 | 0x0800 | 0x0080 | 0x0001);
	CHECK_EQ(c.readReg(REG_DH0), 0xF000);
	CHECK_EQ(c.readReg(REG_DL1), 0x1000 | 0x0100 | 0x0040);
	CHECK_EQ(c.readReg(REG_DH1), 0xF000);

	// 全部押す。D13 と D15 は0のまま 
	in.down[0] = 0xFFFF;
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), 0x5FFF);
	// 各ボタンが、そのビットだけに出る 
	static const u32 ids[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 14 };
	for (u32 i = 0; i < sizeof(ids) / sizeof(ids[0]); i++) {
		in.down[0] = BIT(ids[i]);
		c.writeReg(REG_CRSR0, CR_READ);
		CHECK_EQ(c.readReg(REG_DL0), BIT(ids[i]));
	}
}

static void testControl()
{
	puts("control");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	c.setDevice(0, KPORT_DEV_PAD, 0);
	c.setDevice(1, KPORT_DEV_PAD, 1);

	// TRG なしで書いた IOS、MOD は、そのまま読める 
	c.writeReg(REG_CRSR0, KPORT_CR_IOS | KPORT_CR_MOD);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_IOS | KPORT_SR_MOD);
	CHECK_EQ(in.calls, 0);
	c.writeReg(REG_CRSR0, 0);
	CHECK_EQ(c.readReg(REG_CRSR0), 0);

	// 出力（IOS=0）は、データレジスタの値を残したまま、END だけ立てる 
	c.writeReg(REG_DL0, 0x1234);
	c.writeReg(REG_DH0, 0xABCD);
	c.writeReg(REG_CRSR0, KPORT_CR_TRG);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_END);
	CHECK_EQ(in.calls, 0);
	CHECK_EQ(c.readReg(REG_DH0), 0xABCD);
	CHECK_EQ(c.readReg(REG_DL0), 0x1234);
	CHECK_EQ(c.readReg(REG_CRSR0), 0);

	// END が1の間は、コントロールレジスタを書けない。DL を読めば書ける 
	c.writeReg(REG_CRSR0, KPORT_CR_TRG | KPORT_CR_MOD);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_END | KPORT_SR_MOD);
	c.writeReg(REG_CRSR0, KPORT_CR_IOS);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_END | KPORT_SR_MOD);
	c.readReg(REG_DL0);
	c.writeReg(REG_CRSR0, KPORT_CR_IOS);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_IOS);

	// DH を読んでも END はクリアしない 
	c.writeReg(REG_CRSR0, CR_READ);
	c.readReg(REG_DH0);
	CHECK_EQ(c.readReg(REG_CRSR0) & KPORT_SR_END, KPORT_SR_END);

	// ポートは独立 
	CHECK_EQ(c.readReg(REG_CRSR1), 0);
	c.writeReg(REG_CRSR1, KPORT_CR_IOS);
	CHECK_EQ(c.readReg(REG_CRSR1), KPORT_SR_IOS);
	CHECK_EQ(c.readReg(REG_CRSR0) & KPORT_SR_IOS, KPORT_SR_IOS);

	// リセット 
	c.reset();
	for (u32 i = 0; i < 6; i++) {
		CHECK_EQ(c.readReg(i), 0);
	}
}

static void testDevice()
{
	puts("device");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	in.down[0] = BIT(C62EMU_KP_B1);
	in.down[1] = BIT(C62EMU_KP_B2);
	in.down[11] = BIT(C62EMU_KP_B3);

	// 初期値は、なにもつながっていない。データ0 
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_END | KPORT_SR_IOS);
	CHECK_EQ(c.readReg(REG_DH0), 0);
	CHECK_EQ(c.readReg(REG_DL0), 0);
	CHECK_EQ(in.calls, 0);

	// 装置の id が、そのまま IInput に渡る 
	c.setDevice(0, KPORT_DEV_PAD, 11);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B3));
	CHECK_EQ(in.lastPad, 11);
	c.setDevice(1, KPORT_DEV_PAD, 1);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), BIT(C62EMU_KP_B2));

	// なしに戻す 
	c.setDevice(0, KPORT_DEV_NONE, 0);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0);
	CHECK_EQ(c.readReg(REG_DL0), 0);

	// 範囲外のポートと、MULTITAP は、何もしない 
	c.setDevice(1, KPORT_DEV_PAD, 0);
	c.setDevice(2, KPORT_DEV_MOUSE, 0);
	c.setDevice(1, KPORT_DEV_MULTITAP, 5);
	c.setDevice(1, (KportDevice)KPORT_DEV_COUNT, 5);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), BIT(C62EMU_KP_B1));
	CHECK_EQ(c.readReg(REG_DH1), 0xF000);

	// 装置の接続は、リセットで変わらない 
	c.setDevice(0, KPORT_DEV_MOUSE, 4);
	c.reset();
	in.mx[4] = 5;
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xD000);
	CHECK_EQ(c.readReg(REG_DL0), 0x0500);
}

static void testMouse()
{
	puts("mouse");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	c.setDevice(1, KPORT_DEV_MOUSE, 3);

	// 何もなし。シグネチャだけ 
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DH1), 0xD000);
	CHECK_EQ(c.readReg(REG_DL1), 0x0000);
	CHECK_EQ(in.mouseCalls, 1);

	// X は D15〜D8、Y は D7〜D0。マイナスは2の補数 
	in.mx[3] = 1; in.my[3] = -1;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), 0x01FF);
	in.mx[3] = -2; in.my[3] = 0x10;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), 0xFE10);

	// 範囲は -127〜+127。外は張り付く 
	in.mx[3] = 127; in.my[3] = -127;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), 0x7F81);
	in.mx[3] = 1000; in.my[3] = -1000;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), 0x7F81);
	in.mx[3] = -128; in.my[3] = 128;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), 0x817F);

	// 移動量は、転送のたびに取り直す（前の値は残らない） 
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), 0x0000);

	// ボタン。SW-L が D16、SW-R が D17。パッドのボタンは見ない 
	in.mdown[3] = BIT(C62EMU_KP_MOUSE_L);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DH1), 0xD001);
	c.readReg(REG_DL1);						// END をクリア 
	in.mdown[3] = BIT(C62EMU_KP_MOUSE_R);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DH1), 0xD002);
	c.readReg(REG_DL1);
	in.mdown[3] = BIT(C62EMU_KP_MOUSE_L) | BIT(C62EMU_KP_MOUSE_R);
	in.down[3] = BIT(C62EMU_KP_B1);
	in.mx[3] = 3; in.my[3] = 4;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DH1), 0xD003);
	CHECK_EQ(c.readReg(REG_DL1), 0x0304);

	// 別の mouseId のボタンは、混ざらない 
	in.mdown[2] = BIT(C62EMU_KP_MOUSE_L);
	in.mdown[3] = 0;
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DH1), 0xD000);
	c.readReg(REG_DL1);

	// 出力（IOS=0）のときは、マウスを読まない 
	int n = in.mouseCalls;
	c.writeReg(REG_CRSR1, KPORT_CR_TRG);
	CHECK_EQ(in.mouseCalls, n);
}

static void testTap()
{
	puts("multitap");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	// ポート #0 に、口3つ（pad 4、5、6）。タップは、padId 0 を読まない 
	const KPORTDEV tap3[] = { { KPORT_DEV_PAD, 4 }, { KPORT_DEV_PAD, 5 }, { KPORT_DEV_PAD, 6 } };
	c.setMultitap(0, tap3, 3);
	in.down[4] = BIT(C62EMU_KP_B1);
	in.down[5] = BIT(C62EMU_KP_B2);
	in.down[6] = BIT(C62EMU_KP_B3);
	in.down[0] = BIT(C62EMU_KP_RUN);

	const u32 clr = CR_READ | KPORT_CR_MOD;
	// クリア付きで0番目。クリアなしで1番目、2番目。次はシグネチャ 
	c.writeReg(REG_CRSR0, clr);
	CHECK_EQ(c.readReg(REG_DH0), 0xF000);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B1));
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B2));
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B3));
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xE000);
	CHECK_EQ(c.readReg(REG_DL0), 0x0000);
	// シグネチャのあとも、クリアなしの間はシグネチャのまま 
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xE000);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xE000);
	CHECK_EQ(c.readReg(REG_DL0), 0x0000);
	// クリアで、0番目に戻る 
	c.writeReg(REG_CRSR0, clr);
	CHECK_EQ(c.readReg(REG_DH0), 0xF000);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B1));

	// タップに対応しないソフトは、毎回クリアする。いつも0番目 
	for (int i = 0; i < 4; i++) {
		c.writeReg(REG_CRSR0, clr);
		CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B1));
		CHECK_EQ(c.readReg(REG_DH0), 0xF000);
	}

	// 口にマウス、空の口。マウスのデータは、マウスのまま。空の口は0 
	const KPORTDEV mixed[] = { { KPORT_DEV_PAD, 4 }, { KPORT_DEV_NONE, 0 }, { KPORT_DEV_MOUSE, 2 } };
	c.setMultitap(0, mixed, 3);
	in.mx[2] = 9;
	in.mdown[2] = BIT(C62EMU_KP_MOUSE_R);
	c.writeReg(REG_CRSR0, clr);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B1));
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0);
	CHECK_EQ(c.readReg(REG_DL0), 0);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xD002);
	CHECK_EQ(c.readReg(REG_DL0), 0x0900);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xE000);
	c.readReg(REG_DL0);						// END をクリア 

	// 口に、パッド、マウス、なし以外を指定しても、空の口になる 
	const KPORTDEV bad[] = { { KPORT_DEV_MULTITAP, 4 }, { (KportDevice)KPORT_DEV_COUNT, 4 } };
	c.setMultitap(0, bad, 2);
	c.writeReg(REG_CRSR0, clr);
	CHECK_EQ(c.readReg(REG_DH0), 0);
	c.readReg(REG_DL0);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0);
	c.readReg(REG_DL0);

	// 口の数は、0〜6に丸める。1つなら、次がシグネチャ 
	const KPORTDEV one[] = { { KPORT_DEV_PAD, 4 } };
	c.setMultitap(0, one, 0);
	c.writeReg(REG_CRSR0, clr);
	c.readReg(REG_DL0);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xE000);
	c.readReg(REG_DL0);						// END をクリア 
	KPORTDEV six[KPORT_TAP_MAX];
	for (u32 i = 0; i < KPORT_TAP_MAX; i++) {
		six[i].dev = KPORT_DEV_PAD;
		six[i].id = 6 + i;
		in.down[6 + i] = BIT(C62EMU_KP_B1 + i);
	}
	c.setMultitap(0, six, 99);
	c.writeReg(REG_CRSR0, clr);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B1));
	for (u32 i = 1; i < KPORT_TAP_MAX; i++) {
		c.writeReg(REG_CRSR0, CR_READ);
		CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B1 + i));
	}
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DH0), 0xE000);				// 6個 → 7回目 

	// 装置の変更、リセットで、先頭に戻る 
	c.setMultitap(0, tap3, 3);
	c.writeReg(REG_CRSR0, clr);
	c.readReg(REG_DL0);
	c.writeReg(REG_CRSR0, CR_READ);
	c.readReg(REG_DL0);
	c.reset();
	c.writeReg(REG_CRSR0, CR_READ);			// リセット直後にクリアなしで始めると、1番目から 
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B2));
	c.setMultitap(0, tap3, 3);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B2));
	c.readReg(REG_DL0);

	// ポート #1 は別。パッド 
	c.setDevice(1, KPORT_DEV_PAD, 1);
	in.down[1] = BIT(C62EMU_KP_L);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK_EQ(c.readReg(REG_DL1), BIT(C62EMU_KP_L));

	// タップをパッドに戻せる。範囲外のポート、list が nullptr は何もしない 
	c.setDevice(0, KPORT_DEV_PAD, 5);
	c.writeReg(REG_CRSR0, clr);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B2));
	c.readReg(REG_DL0);
	c.setMultitap(2, tap3, 3);
	c.setMultitap(0, nullptr, 3);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_DL0), BIT(C62EMU_KP_B2));
	c.readReg(REG_DL0);

	// IInput がなければ0 
	kport::Core n(nullptr);
	n.reset();
	n.setMultitap(0, tap3, 3);
	n.writeReg(REG_CRSR0, clr);
	CHECK_EQ(n.readReg(REG_DH0), 0);
}

static void testNoInput()
{
	puts("no input");
	kport::Core c(nullptr);
	c.reset();
	c.setDevice(0, KPORT_DEV_PAD, 0);
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK_EQ(c.readReg(REG_CRSR0), KPORT_SR_END | KPORT_SR_IOS);
	CHECK_EQ(c.readReg(REG_DH0), 0);
	CHECK_EQ(c.readReg(REG_DL0), 0);
}

static void testIrq()
{
	puts("irq");
	InputProbe in;
	kport::Core c(&in);
	c.reset();
	c.setDevice(0, KPORT_DEV_PAD, 0);
	c.setDevice(1, KPORT_DEV_PAD, 1);
	LineProbe l;
	c.setIrqLine(&l);
	CHECK(!l.asserted);
	CHECK_EQ(l.calls, 1);

	// 転送の終了で出る。DL を読むと下がる 
	c.writeReg(REG_CRSR0, CR_READ);
	CHECK(l.asserted);
	int n = l.calls;
	c.readReg(REG_DH0);
	c.readReg(REG_CRSR0);
	CHECK(l.asserted);
	CHECK_EQ(l.calls, n);
	c.readReg(REG_DL0);
	CHECK(!l.asserted);

	// 2つのポートで共有。両方読むまで出ている 
	c.writeReg(REG_CRSR0, CR_READ);
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK(l.asserted);
	c.readReg(REG_DL0);
	CHECK(l.asserted);
	c.readReg(REG_DL1);
	CHECK(!l.asserted);

	// リセットで下がる 
	c.writeReg(REG_CRSR1, CR_READ);
	CHECK(l.asserted);
	c.reset();
	CHECK(!l.asserted);

	// 外す。つなぎ直したときは、今の状態をすぐ伝える 
	c.writeReg(REG_CRSR0, CR_READ);
	c.setIrqLine(nullptr);
	c.readReg(REG_DL0);
	CHECK(l.asserted);				// 外した後は、触らない 
	c.writeReg(REG_CRSR0, CR_READ);
	LineProbe l2;
	c.setIrqLine(&l2);
	CHECK(l2.asserted);
}

static void testViaBus()
{
	puts("via bus");
	InputProbe in;
	bus::Core b(2 * 1024 * 1024);
	kport::Core c(&in);
	c.reset();
	c.setDevice(0, KPORT_DEV_PAD, 0);
	c.setDevice(1, KPORT_DEV_PAD, 1);
	CHECK(b.attachReg(bus::BUSDEV_KPORT, &c));
	in.down[0] = BIT(C62EMU_KP_B2) | BIT(C62EMU_KP_D);
	in.down[1] = BIT(C62EMU_KP_R);

	// ポート #0: CR/SR=0000、DL=0040、DH=0042。ポート #1: 0080、00C0、00C2 
	b.write16(0x80000000, CR_READ);
	CHECK_EQ(b.read16(0x80000000), KPORT_SR_END | KPORT_SR_IOS);
	CHECK_EQ(b.read16(0x80000042), 0xF000);
	CHECK_EQ(b.read16(0x80000040), BIT(C62EMU_KP_B2) | BIT(C62EMU_KP_D));
	CHECK_EQ(b.read16(0x80000000), KPORT_SR_IOS);

	b.write16(0x80000080, CR_READ);
	CHECK_EQ(b.read16(0x800000C0), BIT(C62EMU_KP_R));
	CHECK_EQ(b.read16(0x800000C2), 0xF000);

	// 32ビットのアクセスは、DL、DH の順の16ビット2回 
	b.write16(0x80000000, CR_READ);
	CHECK_EQ(b.read32(0x80000040), 0xF0000000u | BIT(C62EMU_KP_B2) | BIT(C62EMU_KP_D));
	CHECK_EQ(b.read16(0x80000000), KPORT_SR_IOS);
}

int main()
{
	testReset();
	testIds();
	testTransfer();
	testControl();
	testDevice();
	testMouse();
	testTap();
	testNoInput();
	testIrq();
	testViaBus();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
