//--------------------------------------------------------------------------------------------------
// File		: test_bus.cpp
// Desc		: PC-FXGA バスの単体テスト（FXGABOAD.WRI の2.1〜2.3、FXGA_GA.WRI のMMCの記述から）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include <vector>
#include "emu/bus/bus_core.h"
#include "emu/v810/v810_core.h"

using namespace c62emu;
using namespace c62emu::bus;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// 受け取ったバスエラーを溜めるハンドラ 
class Recorder : public IBusErrorHandler {
public:
	void onBusError(const BUSERROR *e) override { list.push_back(*e); }
	std::vector<BUSERROR> list;
};

static void testRam()
{
	puts("ram");
	Core b;
	CHECK_EQ(b.ramSize(), 0x200000);
	b.write32(0x1000, 0x12345678);
	CHECK_EQ(b.read32(0x1000), 0x12345678);
	CHECK_EQ(b.read16(0x1000), 0x5678);			// リトルエンディアン 
	CHECK_EQ(b.read16(0x1002), 0x1234);
	CHECK_EQ(b.read8(0x1003), 0x12);
	b.write8(0x1001, 0xAB);
	CHECK_EQ(b.read32(0x1000), 0x1234AB78);
	b.write16(0x1002, 0xCDEF);
	CHECK_EQ(b.read32(0x1000), 0xCDEFAB78);
	// 末尾と範囲外
	b.write32(0x1FFFFC, 0xA1B2C3D4);
	CHECK_EQ(b.read32(0x1FFFFC), 0xA1B2C3D4);
	b.write32(0x200000, 0xFFFFFFFF);			// Reserved。捨てられる 
	CHECK_EQ(b.read32(0x200000), 0);
	CHECK_EQ(b.read8(0x200000), 0);
	CHECK_EQ(b.read32(0x40000000), 0);
	CHECK_EQ(b.read32(0xE0000000), 0);
	// 大きいRAMは16Mバイトまで 
	Core big(0x2000000);
	CHECK_EQ(big.ramSize(), 0x1000000);
	// メモリモード
	const u32 sizes[4] = { 0x200000, 0x400000, 0x800000, 0x1000000 };
	for (u32 m = 0; m < 4; m++) {
		Core c;
		c.setMemoryMode(m);
		CHECK_EQ(c.ramSize(), sizes[m]);
		c.write32(sizes[m] - 4, 0xCAFEF00D);
		CHECK_EQ(c.read32(sizes[m] - 4), 0xCAFEF00D);
		c.write32(sizes[m], 1);						// 末尾の外 
		CHECK_EQ(c.read32(sizes[m]), 0);
	}
	Core bad;
	bad.setMemoryMode(4);
	CHECK_EQ(bad.ramSize(), 0x200000);
}

static void testRom()
{
	puts("rom");
	Core b;
	CHECK_EQ(b.read32(0xFFFFFFF0), 0);			// ROM未設定 
	std::vector<u8> rom(0x100000, 0);
	for (u32 i = 0; i < rom.size(); i++) rom[i] = (u8)(i * 7 + (i >> 8));
	b.setRom(rom.data(), (u32)rom.size());
	CHECK_EQ(b.read8(0xFF000000), rom[0]);
	CHECK_EQ(b.read8(0xFF000001), rom[1]);
	CHECK_EQ(b.read16(0xFF000010), rom[0x10] | (rom[0x11] << 8));
	CHECK_EQ(b.read32(0xFFFFFFF0), rom[0xFFFF0] | (rom[0xFFFF1] << 8) | (rom[0xFFFF2] << 16) | ((u32)rom[0xFFFF3] << 24));
	// 1Mバイトごとのイメージ 
	for (u32 k = 0; k < 16; k++) {
		CHECK_EQ(b.read8(0xFF000000 + k * 0x100000 + 0x1234), rom[0x1234]);
	}
	// ROMへの書き込みは捨てる。FF000000より下は別領域 
	b.write8(0xFF000000, (u8)~rom[0]);
	CHECK_EQ(b.read8(0xFF000000), rom[0]);
	CHECK_EQ(b.read32(0xFEFFFFF0), 0);
	// 小さいROMは0xFFで埋めて繰り返す 
	Core c;
	u8 small[3] = { 1, 2, 3 };
	c.setRom(small, 3);
	CHECK_EQ(c.read8(0xFF000002), 3);
	CHECK_EQ(c.read8(0xFF000003), 0xFF);
	CHECK_EQ(c.read8(0xFF000004), 1);
}

// V810 を実際につないで、ROMのリセットベクタから動かす 
static void testWithCpu()
{
	puts("v810 on bus");
	Core b;
	std::vector<u8> rom(0x100000, 0);
	auto put16 = [&](u32 off, u16 v) { rom[off] = (u8)v; rom[off + 1] = (u8)(v >> 8); };
	// FFFFFFF0: JR -0x100 （リセットベクタは16バイトしかないので、手前へ飛ばす） 
	u32 disp = (u32)(-0x100) & 0x3FFFFFF;
	put16(0xFFFF0, (u16)(0x2A << 10 | (disp >> 16)));
	put16(0xFFFF2, (u16)disp);
	u32 p = 0xFFEF0;
	// r1 = 0x00010000; r2 = 0x1234; ST.W r2,0[r1]; r3 = 0x80000F00; ST.H r2,2[r3]; HALT 
	struct W { u16 a, b; };
	W code[] = {
		{ (u16)(0x2F << 10 | 1 << 5 | 0), 0x0001 },		// MOVHI 0x0001,r0,r1
		{ (u16)(0x28 << 10 | 2 << 5 | 0), 0x1234 },		// MOVEA 0x1234,r0,r2
		{ (u16)(0x37 << 10 | 2 << 5 | 1), 0x0000 },		// ST.W r2,0[r1]
		{ (u16)(0x2F << 10 | 3 << 5 | 0), 0x8000 },		// MOVHI 0x8000,r0,r3
		{ (u16)(0x28 << 10 | 3 << 5 | 3), 0x0F00 },		// MOVEA 0x0F00,r3,r3
		{ (u16)(0x35 << 10 | 2 << 5 | 3), 0x0002 },		// ST.H r2,2[r3]
	};
	for (auto &w : code) { put16(p, w.a); put16(p + 2, w.b); p += 4; }
	put16(p, 0x1A << 10);							// HALT
	b.setRom(rom.data(), (u32)rom.size());
	v810::Core cpu(&b);
	cpu.reset();
	for (int i = 0; i < 20; i++) cpu.step();
	CHECK_EQ(b.read32(0x10000), 0x1234);
	CHECK_EQ(b.errorCount(), 1);					// I/Oイメージへの書き込みは、まだ取り付けなし
	CHECK(cpu.context()->isHalted());
}

static void testErrors()
{
	puts("bus error");
	Core b;
	Recorder r;
	CHECK_EQ(b.read32(0x200000), 0);			// ハンドラ無しでも数える 
	CHECK_EQ(b.errorCount(), 1);
	b.setErrorHandler(&r);

	// 主メモリの外 
	b.read8(0x300000);
	CHECK_EQ(r.list.size(), 1);
	CHECK_EQ(r.list[0].reason, BUSERR_RESERVED_MEM);
	CHECK(!r.list[0].write && !r.list[0].io);
	CHECK_EQ(r.list[0].addr, 0x300000);
	CHECK_EQ(r.list[0].width, 1);
	b.write16(0x40000000, 0x1234);
	CHECK_EQ(r.list[1].reason, BUSERR_RESERVED_MEM);
	CHECK(r.list[1].write);
	CHECK_EQ(r.list[1].data, 0x1234);
	CHECK_EQ(r.list[1].width, 2);
	// 主メモリの末尾をまたぐ 
	b.write32(0x1FFFFE, 0);
	b.read32(0x1FFFFE);
	b.read16(0x1FFFFF);
	CHECK_EQ(r.list.size(), 5);
	CHECK_EQ(r.list[4].reason, BUSERR_RESERVED_MEM);
	// 末尾ぴったりはエラーではない 
	b.read32(0x1FFFFC);
	b.read8(0x1FFFFF);
	CHECK_EQ(r.list.size(), 5);
	// 32ビットは1回だけ通知 
	size_t n = r.list.size();
	b.read32(0x500000);
	b.write32(0x500000, 1);
	CHECK_EQ(r.list.size(), n + 2);
	// I/O空間（デバイスはまだ無い）。io=true 
	n = r.list.size();
	b.in16(0x800);
	CHECK_EQ(r.list[n].reason, BUSERR_RESERVED_IO);
	CHECK(r.list[n].io && !r.list[n].write);
	b.out32(0x400, 5);							// デバイスの領域（まだ未接続）
	CHECK_EQ(r.list[n + 1].reason, BUSERR_NOT_ATTACHED);
	CHECK(r.list[n + 1].io && r.list[n + 1].write);
	CHECK_EQ(r.list[n + 1].width, 4);
	CHECK_EQ(r.list.size(), n + 2);
	// I/Oイメージ、ビットストリング用の窓（まだ未接続） 
	n = r.list.size();
	b.read16(0x80000400);
	CHECK_EQ(r.list[n].reason, BUSERR_NOT_ATTACHED);
	CHECK(!r.list[n].io);
	b.read16(0xA0000000);
	CHECK_EQ(r.list[n + 1].reason, BUSERR_NOT_ATTACHED);
	b.write16(0xB4000000, 1);
	CHECK_EQ(r.list[n + 2].reason, BUSERR_NOT_ATTACHED);
	// ROM。未設定は取り付けなし、設定後は書き込みだけがエラー 
	n = r.list.size();
	b.read16(0xFFFFFFF0);
	CHECK_EQ(r.list[n].reason, BUSERR_NOT_ATTACHED);
	u8 rom[4] = { 1, 2, 3, 4 };
	b.setRom(rom, 4);
	b.read32(0xFF000000);
	CHECK_EQ(r.list.size(), n + 1);
	b.write8(0xFF000000, 9);
	CHECK_EQ(r.list[n + 1].reason, BUSERR_ROM_WRITE);
	CHECK_EQ(b.read8(0xFF000000), 1);
	// 正常なアクセスは通知しない 
	n = r.list.size();
	b.write32(0x100, 1);
	CHECK_EQ(r.list.size(), n);
	// 外すと通知されない 
	b.setErrorHandler(nullptr);
	b.read8(0x300000);
	CHECK_EQ(r.list.size(), n);
	// 表示用ハンドラは落ちない 
	BusErrorPrinter pr;
	BUSERROR e = { BUSERR_ROM_WRITE, true, false, 0xFF000000, 4, 0x1234 };
	pr.onBusError(&e);
}

static void testWait()
{
	puts("wait");
	Core b;
	u8 rom[4] = { 1, 2, 3, 4 };
	b.setRom(rom, 4);
	// DRAM は0ウェイト 
	b.write32(0x100, 1);
	b.read32(0x100);
	b.read8(0x105);
	CHECK_EQ(b.waitCycles(), 0);
	// ROM は16ビット幅で2ウェイト。32ビットは2回 
	b.read8(0xFF000000);
	CHECK_EQ(b.waitCycles(), 2);
	b.read16(0xFF000000);
	CHECK_EQ(b.waitCycles(), 2);
	b.read32(0xFF000000);
	CHECK_EQ(b.waitCycles(), 4);
	b.read8(0xFF000000);
	b.read16(0xFF000000);
	CHECK_EQ(b.waitCycles(), 4);				// 積み上がる 
	CHECK_EQ(b.waitCycles(), 0);				// 呼ぶと0に戻る 
	// エラーになるアクセスは待たない 
	b.read32(0x300000);
	b.out16(0x400, 1);
	CHECK_EQ(b.waitCycles(), 0);
}

static void testDecode()
{
	puts("decode");
	Core b;
	Recorder r;
	b.setErrorHandler(&r);
	struct { bool mem; u32 addr; BusErrorReason why; } t[] = {
		{ false, 0x000, BUSERR_NOT_ATTACHED },			// K-PORT 
		{ false, 0x6FF, BUSERR_NOT_ATTACHED },			// HuC6272 の終わり 
		{ false, 0x700, BUSERR_NOT_ATTACHED },			// ソフトリセット 
		{ false, 0x800, BUSERR_RESERVED_IO },
		{ false, 0xBFF, BUSERR_RESERVED_IO },
		{ false, 0xC00, BUSERR_NOT_ATTACHED },			// システム制御 
		{ false, 0xD00, BUSERR_RESERVED_IO },
		{ false, 0xE00, BUSERR_NOT_ATTACHED },			// 割り込みコントローラ 
		{ false, 0xF00, BUSERR_NOT_ATTACHED },			// タイマ 
		{ false, 0x1000, BUSERR_RESERVED_IO },
		{ false, 0x400000, BUSERR_NOT_ATTACHED },		// 拡張I/O 
		{ false, 0x4000FF, BUSERR_NOT_ATTACHED },
		{ false, 0x400100, BUSERR_RESERVED_IO },
		{ false, 0x500000, BUSERR_NOT_ATTACHED },		// HuC6273 
		{ false, 0x5FFFFF, BUSERR_NOT_ATTACHED },
		{ false, 0x600000, BUSERR_RESERVED_IO },
		{ false, 0x40000000, BUSERR_RESERVED_IO },		// I/O空間の外 
		{ true, 0x80000300, BUSERR_NOT_ATTACHED },		// I/Oイメージ 
		{ true, 0x80000800, BUSERR_RESERVED_IO },
		{ true, 0x9FFFFFFE, BUSERR_RESERVED_IO },
		{ true, 0xA0000000, BUSERR_NOT_ATTACHED },		// 窓（リード） 
		{ true, 0xBC000000, BUSERR_RESERVED_MEM },		// リードで、ライトの窓 
		{ true, 0x01000000, BUSERR_RESERVED_MEM },		// 主メモリの外 
		{ true, 0xC0000000, BUSERR_RESERVED_MEM },
		{ true, 0xF7FFFFFE, BUSERR_RESERVED_MEM },
		{ true, 0xF8000000, BUSERR_NOT_ATTACHED },		// デバッガ・パラレルポート 
		{ true, 0xF8000006, BUSERR_NOT_ATTACHED },
		{ true, 0xF8000008, BUSERR_RESERVED_MEM },
		{ true, 0xFEFFFFFE, BUSERR_RESERVED_MEM },
		{ true, 0xFF000000, BUSERR_NOT_ATTACHED },		// ROM未設定 
		{ true, 0xFFFFFFFE, BUSERR_NOT_ATTACHED },
	};
	for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
		size_t n = r.list.size();
		if (t[i].mem) b.read16(t[i].addr); else b.in16(t[i].addr);
		CHECK_EQ(r.list.size(), n + 1);
		if (r.list.size() == n + 1) CHECK_EQ(r.list[n].reason, t[i].why);
	}
	// 窓のライト側に書く（ライトの窓）と、リード側に書く 
	size_t n = r.list.size();
	b.write16(0xB4000000, 1);
	CHECK_EQ(r.list[n].reason, BUSERR_NOT_ATTACHED);
	b.write16(0xA4000000, 1);
	CHECK_EQ(r.list[n + 1].reason, BUSERR_RESERVED_MEM);
}

int main()
{
	testRam();
	testRom();
	testWithCpu();
	testErrors();
	testWait();
	testDecode();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
