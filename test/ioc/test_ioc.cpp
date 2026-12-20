//--------------------------------------------------------------------------------------------------
// File		: test_ioc.cpp
// Desc		: IOC（ゲートアレイのオンボードレジスタ）の単体テスト
//			: 資料（FXGABOAD.WRI 2.8）にあるのは、拡張バスリセット、7AR、BKUP、VERSION。
//			: REFMASK、WAIT、KCS は SYSBOARD.H に名前だけ（ioc_core.h の CAUTION）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include "emu/ioc/ioc_core.h"
#include "emu/bus/bus_core.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// HuC6270 の代わり。AR、DR を受けるだけ
class FakeVdc : public IArDrPort {
public:
	FakeVdc() : ar(0), arWrites(0) { }
	virtual void writeAR(u32 part, u16 data) override { (void)part; ar = data; arWrites++; }
	u16 ar;
	u32 arWrites;
};

static void testReset()
{
	puts("reset");
	ioc::Core c;
	c.reset();

	// 実機（FXDB 起動後）で読んだ値。VERSION は 0001、ほかは 0000
	CHECK_EQ(c.readReg(IOC_REG_VERSION), 0x0001);
	CHECK_EQ(c.readReg(IOC_REG_BKUP), 0);
	CHECK_EQ(c.readReg(IOC_REG_REFMASK), 0);
	CHECK_EQ(c.readReg(IOC_REG_WAIT), 0);
	CHECK_EQ(c.readReg(IOC_REG_KCS), 0);
	CHECK_EQ(c.readReg(IOC_REG_RESET), 0);
	CHECK_EQ(c.readReg(IOC_REG_7AR_A), 0);
	CHECK_EQ(c.readReg(IOC_REG_7AR_B), 0);
	CHECK(!c.isExtReset());
	CHECK(!c.isBackupBramEnabled());
	CHECK(!c.isBackupCardEnabled());
	CHECK(!c.isKportClock256());
	CHECK_EQ(c.readReg(IOC_REG_COUNT), 0);		// 範囲外は0
}

static void testExtReset()
{
	puts("ext reset");
	ioc::Core c;
	c.reset();

	c.writeReg(IOC_REG_RESET, 1);
	CHECK(c.isExtReset());
	CHECK_EQ(c.readReg(IOC_REG_RESET), 1);
	// bit0 以外は保持しない
	c.writeReg(IOC_REG_RESET, 0xFFFE);
	CHECK(!c.isExtReset());
	CHECK_EQ(c.readReg(IOC_REG_RESET), 0);
	c.writeReg(IOC_REG_RESET, 0xFFFF);
	CHECK_EQ(c.readReg(IOC_REG_RESET), 1);
	// リセットで解除
	c.reset();
	CHECK(!c.isExtReset());
}

static void testBackup()
{
	puts("backup");
	ioc::Core c;
	c.reset();

	c.writeReg(IOC_REG_BKUP, IOC_BKUP_BRAM);
	CHECK(c.isBackupBramEnabled());
	CHECK(!c.isBackupCardEnabled());
	c.writeReg(IOC_REG_BKUP, IOC_BKUP_CARD);
	CHECK(!c.isBackupBramEnabled());
	CHECK(c.isBackupCardEnabled());
	c.writeReg(IOC_REG_BKUP, 0xFFFF);
	CHECK(c.isBackupBramEnabled());
	CHECK(c.isBackupCardEnabled());
	CHECK_EQ(c.readReg(IOC_REG_BKUP), 3);
	c.reset();
	CHECK_EQ(c.readReg(IOC_REG_BKUP), 0);
}

static void testReadOnly()
{
	puts("read only");
	ioc::Core c;
	c.reset();
	c.onArWrite(0, 0x0012);
	c.onArWrite(1, 0x0013);

	// VERSION、7AR は、書いても変わらない
	c.writeReg(IOC_REG_VERSION, 0x1234);
	c.writeReg(IOC_REG_7AR_A, 0x1234);
	c.writeReg(IOC_REG_7AR_B, 0x1234);
	CHECK_EQ(c.readReg(IOC_REG_VERSION), 0x0001);
	CHECK_EQ(c.readReg(IOC_REG_7AR_A), 0x0012);
	CHECK_EQ(c.readReg(IOC_REG_7AR_B), 0x0013);
	// 範囲外の番号への書き込みは、何も起こさない
	c.writeReg(IOC_REG_COUNT, 0xFFFF);
	c.writeReg(99, 0xFFFF);
	CHECK_EQ(c.readReg(IOC_REG_BKUP), 0);
	CHECK_EQ(c.readReg(IOC_REG_RESET), 0);
}

static void testLatches()
{
	puts("latches");
	ioc::Core c;
	c.reset();

	c.writeReg(IOC_REG_REFMASK, 0xA5C3);
	c.writeReg(IOC_REG_WAIT, 0x5A3C);
	CHECK_EQ(c.readReg(IOC_REG_REFMASK), 0xA5C3);
	CHECK_EQ(c.readReg(IOC_REG_WAIT), 0x5A3C);
	CHECK_EQ(c.refMask(), 0xA5C3);
	CHECK_EQ(c.ioWait(), 0x5A3C);
	// KCS は bit0 だけ
	c.writeReg(IOC_REG_KCS, 0xFFFF);
	CHECK_EQ(c.readReg(IOC_REG_KCS), 1);
	CHECK(c.isKportClock256());
	c.writeReg(IOC_REG_KCS, 0xFFFE);
	CHECK_EQ(c.readReg(IOC_REG_KCS), 0);
	CHECK(!c.isKportClock256());
	// ほかのレジスタに影響しない
	CHECK_EQ(c.readReg(IOC_REG_BKUP), 0);
	CHECK_EQ(c.readReg(IOC_REG_RESET), 0);

	c.reset();
	CHECK_EQ(c.readReg(IOC_REG_REFMASK), 0);
	CHECK_EQ(c.readReg(IOC_REG_WAIT), 0);
}

static void testArHold()
{
	puts("7ar");
	ioc::Core c;
	c.reset();

	// 7AR_A と 7AR_B は別々。最後に書いた値を保持
	c.onArWrite(0, 0x0005);
	c.onArWrite(1, 0x0006);
	CHECK_EQ(c.readReg(IOC_REG_7AR_A), 0x0005);
	CHECK_EQ(c.readReg(IOC_REG_7AR_B), 0x0006);
	c.onArWrite(0, 0x0007);
	CHECK_EQ(c.readReg(IOC_REG_7AR_A), 0x0007);
	CHECK_EQ(c.readReg(IOC_REG_7AR_B), 0x0006);
	// 範囲外の番号は無視
	c.onArWrite(2, 0xFFFF);
	CHECK_EQ(c.readReg(IOC_REG_7AR_A), 0x0007);
	CHECK_EQ(c.readReg(IOC_REG_7AR_B), 0x0006);
	c.reset();
	CHECK_EQ(c.readReg(IOC_REG_7AR_A), 0);
	CHECK_EQ(c.readReg(IOC_REG_7AR_B), 0);
}

// バスにつないで、I/O アドレスから届くか
static void testOnBus()
{
	puts("on bus");
	bus::Core b;
	ioc::Core c;
	c.reset();
	FakeVdc a, bb;
	CHECK(b.attachReg(bus::BUSDEV_EXT_RESET, &c));
	CHECK(b.attachReg(bus::BUSDEV_SYSTEM_CTRL, &c));
	CHECK(b.attachArDr(bus::BUSDEV_C6270A, &a));
	CHECK(b.attachArDr(bus::BUSDEV_C6270B, &bb));
	b.setSupArWatch(&c);

	// 実機で読んだ値（I/O、I/O イメージのどちらでも）
	CHECK_EQ(b.in16(0xCC0), 0x0001);
	CHECK_EQ(b.read16(0x80000CC0u), 0x0001);
	CHECK_EQ(b.in16(0xC80), 0);
	CHECK_EQ(b.in16(0xD00), 0);
	CHECK_EQ(b.in16(0xD40), 0);
	CHECK_EQ(b.in16(0xD80), 0);
	CHECK_EQ(b.in16(0x700), 0);
	CHECK_EQ(b.errorCount(), 0);

	// 書き込みが、正しいレジスタに届く
	b.out16(0x700, 1);
	CHECK(c.isExtReset());
	b.out16(0xC80, 3);
	CHECK(c.isBackupBramEnabled() && c.isBackupCardEnabled());
	b.out16(0xD00, 0x1111);
	b.out16(0xD40, 0x2222);
	b.out16(0xD80, 1);
	CHECK_EQ(c.refMask(), 0x1111);
	CHECK_EQ(c.ioWait(), 0x2222);
	CHECK(c.isKportClock256());
	CHECK_EQ(b.in16(0x700), 1);
	CHECK_EQ(b.in16(0xC80), 3);

	// HuC6270 #0（0400）、#1（0500）の AR（+0）に書くと、7AR に入る。HuC6270 にも届く
	b.out16(0x400, 0x0009);
	CHECK_EQ(b.in16(0xC00), 0x0009);
	CHECK_EQ(b.in16(0xC40), 0);
	CHECK_EQ(a.ar, 0x0009);
	b.out16(0x500, 0x000B);
	CHECK_EQ(b.in16(0xC40), 0x000B);
	CHECK_EQ(b.in16(0xC00), 0x0009);
	CHECK_EQ(bb.ar, 0x000B);
	CHECK_EQ(a.arWrites, 1);
	CHECK_EQ(bb.arWrites, 1);

	// DR（+4）への書き込みは、7AR を変えない
	b.out16(0x404, 0x1234);
	b.out16(0x504, 0x1234);
	CHECK_EQ(b.in16(0xC00), 0x0009);
	CHECK_EQ(b.in16(0xC40), 0x000B);
	// バイト +2（AR の上位側）は、7AR の対象ではない
	b.out16(0x402, 0x00FF);
	b.out16(0x502, 0x00FF);
	CHECK_EQ(b.in16(0xC00), 0x0009);
	CHECK_EQ(b.in16(0xC40), 0x000B);
	// I/O イメージ経由の AR 書き込みも同じ
	b.write16(0x80000400u, 0x000C);
	CHECK_EQ(b.in16(0xC00), 0x000C);
	// ほかのデバイスの書き込みは、7AR に入らない
	FakeVdc k;
	b.attachArDr(bus::BUSDEV_C6272, &k);
	b.out16(0x600, 0x0001);
	CHECK_EQ(b.in16(0xC00), 0x000C);
	CHECK_EQ(b.in16(0xC40), 0x000B);
	CHECK_EQ(b.errorCount(), 0);

	// 通知先を外すと、保持しない
	b.setSupArWatch(nullptr);
	b.out16(0x400, 0x0001);
	CHECK_EQ(b.in16(0xC00), 0x000C);
	CHECK_EQ(a.ar, 0x0001);
}

int main()
{
	testReset();
	testExtReset();
	testBackup();
	testReadOnly();
	testLatches();
	testArHold();
	testOnBus();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
