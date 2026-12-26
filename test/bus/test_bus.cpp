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

// アクセスを記録するだけの口（レジスタ番号）
class RegProbe : public IRegPort {
public:
	RegProbe() : reads(0), writes(0), lastNo(0xFFFFFFFF), lastData(0), value(0) { }
	u16 readReg(u32 no) override { reads++; lastNo = no; return value; }
	void writeReg(u32 no, u16 data) override { writes++; lastNo = no; lastData = data; }
	int reads, writes;
	u32 lastNo;
	u16 lastData, value;
};

// アクセスを記録するだけの口（AR/DR）。最後の呼び出しの種類と part を覚える
class ArDrProbe : public IArDrPort {
public:
	enum Call { NONE, SR, AR, DRR, DRW };
	ArDrProbe() : calls(0), last(NONE), lastPart(0xFFFFFFFF), lastData(0), value(0) { }
	u16 readSR(u32 part) override { calls++; last = SR; lastPart = part; return (u16)(value + part); }
	void writeAR(u32 part, u16 data) override { calls++; last = AR; lastPart = part; lastData = data; }
	u16 readDR(u32 part) override { calls++; last = DRR; lastPart = part; return (u16)(value + part); }
	void writeDR(u32 part, u16 data) override { calls++; last = DRW; lastPart = part; lastData = data; }
	int calls;
	Call last;
	u32 lastPart;
	u16 lastData, value;
};

// アクセスを記録するだけの口（領域）
class MemProbe : public IMemPort {
public:
	MemProbe() : calls(0), lastOffset(0xFFFFFFFF), lastData(0) { }
	u16 readMem(u32 offset) override { calls++; lastOffset = offset; return (u16)(offset >> 1); }
	void writeMem(u32 offset, u16 data) override { calls++; lastOffset = offset; lastData = data; }
	int calls;
	u32 lastOffset;
	u16 lastData;
};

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

static void testIo()
{
	puts("io");

	// レジスタ型のデバイスのレジスタ番号。{ デバイス, I/Oアドレス, 読むときの番号, 書くときの番号, 8ビット幅か }
	// 番号が -1 の向きは、デバイスを呼ばない（バスエラーにもしない）
	struct { BusDevice dev; u32 addr; int rd; int wr; bool w8; } t[] = {
		{ BUSDEV_KPORT, 0x000, 0, 0, false }, { BUSDEV_KPORT, 0x040, 1, 1, false }, { BUSDEV_KPORT, 0x042, 2, 2, false },
		{ BUSDEV_KPORT, 0x080, 3, 3, false }, { BUSDEV_KPORT, 0x0C0, 4, 4, false }, { BUSDEV_KPORT, 0x0C2, 5, 5, false },
		{ BUSDEV_C6230, 0x100, -1, 0x00, true }, { BUSDEV_C6230, 0x112, -1, 0x09, true },
		{ BUSDEV_C6230, 0x120, -1, 0x10, true }, { BUSDEV_C6230, 0x12C, -1, 0x16, true },
		{ BUSDEV_C6271, 0x200, -1, 0, true }, { BUSDEV_C6271, 0x202, -1, 6, true }, { BUSDEV_C6271, 0x204, -1, 1, true },
		{ BUSDEV_C6271, 0x208, -1, 2, true }, { BUSDEV_C6271, 0x20C, -1, 3, true }, { BUSDEV_C6271, 0x210, -1, 4, true },
		{ BUSDEV_C6271, 0x214, -1, 5, true },
		{ BUSDEV_SCU, 0x720, 0, 0, false }, { BUSDEV_SCU, 0x722, 1, 1, false }, { BUSDEV_SCU, 0x728, 2, 2, false },
		{ BUSDEV_PTC, 0x730, 0, 0, false }, { BUSDEV_PTC, 0x732, 1, 1, false },
		{ BUSDEV_PTC, 0x734, 2, 2, false }, { BUSDEV_PTC, 0x736, 3, 3, false },
		{ BUSDEV_SYSTEM_CTRL, 0xD00, 4, 4, false }, { BUSDEV_SYSTEM_CTRL, 0xD40, 5, 5, false },
		{ BUSDEV_SYSTEM_CTRL, 0xD80, 6, 6, false },
		{ BUSDEV_EXT_RESET, 0x700, 7, 7, false },
		{ BUSDEV_SYSTEM_CTRL, 0xC00, 0, 0, false }, { BUSDEV_SYSTEM_CTRL, 0xC40, 1, 1, false },
		{ BUSDEV_SYSTEM_CTRL, 0xC80, 2, 2, false }, { BUSDEV_SYSTEM_CTRL, 0xCC0, 3, 3, false },
		{ BUSDEV_INTERRUPT, 0xE00, 0, 0, false }, { BUSDEV_INTERRUPT, 0xE40, 1, 1, false },
		{ BUSDEV_INTERRUPT, 0xE80, 2, 2, false }, { BUSDEV_INTERRUPT, 0xEC0, 3, 3, false },
		{ BUSDEV_TIMER, 0xF00, 0, 0, false }, { BUSDEV_TIMER, 0xF80, 1, 1, false }, { BUSDEV_TIMER, 0xFC0, 2, -1, false },
		{ BUSDEV_EXT_IO, 0x400004, 2, 2, false }, { BUSDEV_EXT_IO, 0x4000FE, 0x7F, 0x7F, false },
		{ BUSDEV_C6273, 0x500000, 1, 0, false }, { BUSDEV_C6273, 0x500002, 1, 0, false },
		{ BUSDEV_C6273, 0x500004, 2, 2, false }, { BUSDEV_C6273, 0x50000E, -1, 7, false },
		{ BUSDEV_C6273, 0x500010, 8, 8, false }, { BUSDEV_C6273, 0x50002A, 21, -1, false },
		{ BUSDEV_C6273, 0x50002E, 24, 23, false }, { BUSDEV_C6273, 0x500030, 25, 25, false },
		{ BUSDEV_C6273, 0x500032, 26, -1, false }, { BUSDEV_C6273, 0x50003C, 27, 27, false },
		{ BUSDEV_C6273, 0x500040, 28, 28, false }, { BUSDEV_C6273, 0x500042, 29, 29, false },
		{ BUSDEV_C6273, 0x500060, 30, -1, false }, { BUSDEV_C6273, 0x50007E, 45, -1, false },
	};
	const BusDevice regDevs[] = {
		BUSDEV_KPORT, BUSDEV_C6230, BUSDEV_C6271, BUSDEV_EXT_RESET, BUSDEV_SYSTEM_CTRL,
		BUSDEV_INTERRUPT, BUSDEV_TIMER, BUSDEV_EXT_IO, BUSDEV_C6273, BUSDEV_SCU, BUSDEV_PTC
	};
	const int nDev = sizeof(regDevs) / sizeof(regDevs[0]);
	for (size_t i = 0; i < sizeof(t) / sizeof(t[0]); i++) {
		Core b;
		Recorder rec;
		b.setErrorHandler(&rec);
		RegProbe p[nDev];
		for (int k = 0; k < nDev; k++) CHECK(b.attachReg(regDevs[k], &p[k]));
		int self = 0;
		for (int k = 0; k < nDev; k++) if (regDevs[k] == t[i].dev) self = k;
		p[self].value = 0x1234;

		// 読み出し。8ビット幅は下位8ビットだけ
		u32 expect = t[i].rd < 0 ? 0 : (t[i].w8 ? 0x34 : 0x1234);
		CHECK_EQ(b.in16(t[i].addr), expect);
		CHECK_EQ(p[self].reads, t[i].rd < 0 ? 0 : 1);
		if (t[i].rd >= 0) CHECK_EQ(p[self].lastNo, t[i].rd);
		// 書き込み
		b.out16(t[i].addr, 0xA5C3);
		CHECK_EQ(p[self].writes, t[i].wr < 0 ? 0 : 1);
		if (t[i].wr >= 0) {
			CHECK_EQ(p[self].lastNo, t[i].wr);
			CHECK_EQ(p[self].lastData, t[i].w8 ? 0xC3 : 0xA5C3);
		}
		// メモリ空間のイメージも同じ
		b.write16(0x80000000 + t[i].addr, 0x1111);
		CHECK_EQ(p[self].writes, t[i].wr < 0 ? 0 : 2);
		CHECK_EQ(b.read16(0x80000000 + t[i].addr), expect);
		// I/O空間のイメージも同じ（SDK は、HuC6273 を IN、OUT 命令の 0x80500000 で使う）
		b.out16(0x80000000 + t[i].addr, 0x2222);
		CHECK_EQ(p[self].writes, t[i].wr < 0 ? 0 : 3);
		CHECK_EQ(b.in16(0x80000000 + t[i].addr), expect);
		// ほかのデバイスは触られていない。バスエラーにもならない
		for (int k = 0; k < nDev; k++) if (k != self) CHECK_EQ(p[k].reads + p[k].writes, 0);
		CHECK_EQ(rec.list.size(), 0);
	}

	// 表にない場所は Reserved のバスエラー。デバイスは呼ばれない。32ビットは1回だけ通知
	{
		Core b;
		Recorder rec;
		b.setErrorHandler(&rec);
		RegProbe sb, ra, k, nt;
		b.attachReg(BUSDEV_C6230, &sb);
		b.attachReg(BUSDEV_C6271, &ra);
		b.attachReg(BUSDEV_KPORT, &k);
		b.attachReg(BUSDEV_C6273, &nt);
		RegProbe misc[5];
		const BusDevice miscDev[5] = { BUSDEV_EXT_RESET, BUSDEV_SCU, BUSDEV_PTC, BUSDEV_SYSTEM_CTRL, BUSDEV_TIMER };
		for (int m = 0; m < 5; m++) b.attachReg(miscDev[m], &misc[m]);
		u32 bad[] = { 0x114, 0x130, 0x702, 0x724, 0x73A, 0xDC0, 0xFC4, 0x206, 0x218, 0x010, 0x500034, 0x500044, 0x500080, 0x50FFFE };
		u32 n = 0;
		for (u32 a : bad) {
			CHECK_EQ(b.in16(a), 0);
			n++;
			CHECK_EQ(rec.list.size(), n);
			CHECK_EQ(rec.list[n - 1].reason, BUSERR_RESERVED_IO);
			CHECK_EQ(rec.list[n - 1].addr, a);
			b.out16(a, 1);
			n++;
			CHECK_EQ(rec.list.size(), n);
			CHECK(rec.list[n - 1].write);
		}
		CHECK_EQ(sb.reads + sb.writes + ra.reads + ra.writes + k.reads + k.writes + nt.reads + nt.writes, 0);
		for (int m = 0; m < 5; m++) CHECK_EQ(misc[m].reads + misc[m].writes, 0);
		b.in32(0x500030 + 0x4);		// 0x500034（表にない）と 0x500036（表にない）。1回だけ
		CHECK_EQ(rec.list.size(), n + 1);
		CHECK_EQ(rec.list[n].width, 4);
		CHECK_EQ(nt.reads, 0);
	}

	// HuC6273 のコマンドFIFO。32ビットの書き込みは、別の値で2回書いたのと同じ（下位が先）。
	// 0x50_0000、0x50_0002 のどちらも CFIFO（番号0）への書き込み
	{
		struct Seq : public IRegPort {
			Seq() : n(0) { }
			u16 readReg(u32 no) override { rdNo[n < 4 ? n : 3] = no; n++; return (u16)(0x100 + n); }
			void writeReg(u32 no, u16 data) override { wrNo[n < 4 ? n : 3] = no; val[n < 4 ? n : 3] = data; n++; }
			int n;
			u32 rdNo[4], wrNo[4];
			u16 val[4];
		} q;
		Core c;
		Recorder rec;
		c.setErrorHandler(&rec);
		CHECK(c.attachReg(BUSDEV_C6273, &q));
		c.out32(0x500000, 0xBBBBAAAA);
		CHECK_EQ(q.n, 2);
		CHECK_EQ(q.wrNo[0], 0);
		CHECK_EQ(q.wrNo[1], 0);
		CHECK_EQ(q.val[0], 0xAAAA);
		CHECK_EQ(q.val[1], 0xBBBB);
		q.n = 0;
		c.write32(0x80500002 - 2, 0x22221111);		// メモリ空間のイメージも同じ
		CHECK_EQ(q.n, 2);
		CHECK_EQ(q.val[0], 0x1111);
		CHECK_EQ(q.val[1], 0x2222);
		q.n = 0;
		CHECK_EQ(c.in32(0x500000), 0x00020001 + 0x100 * 0x10001);	// CFST を2回読む（値は 0x101、0x102）
		CHECK_EQ(q.n, 2);
		CHECK_EQ(q.rdNo[0], 1);
		CHECK_EQ(q.rdNo[1], 1);
		CHECK_EQ(rec.list.size(), 0);
	}

	// 8ビット幅のデバイス（PIO）。1回のアクセスはD7-D0の1回だけ。奇数アドレスはデバイスに届かない
	{
		Core c;
		RegProbe sb;
		c.attachReg(BUSDEV_PIO, &sb);
		sb.value = 0x7788;
		CHECK_EQ(c.read8(0xF8000002), 0x88);
		CHECK_EQ(sb.lastNo, 1);
		c.write8(0xF8000004, 0x12);
		CHECK_EQ(sb.lastNo, 2);
		CHECK_EQ(sb.lastData, 0x12);
		CHECK_EQ(sb.reads, 1);
		CHECK_EQ(sb.writes, 1);
		CHECK_EQ(c.read8(0xF8000003), 0);		// 奇数。届かない
		c.write8(0xF8000003, 0x34);
		CHECK_EQ(sb.reads, 1);
		CHECK_EQ(sb.writes, 1);
		c.write16(0xF8000006, 0x1234);			// 16ビットも1回。上位バイトは捨てる
		CHECK_EQ(sb.writes, 2);
		CHECK_EQ(sb.lastNo, 3);
		CHECK_EQ(sb.lastData, 0x34);
		// 32ビットは16ビット2回（下位が先）→ レジスタ2つ
		sb.writes = 0;
		c.write32(0xF8000000, 0x44332211);
		CHECK_EQ(sb.writes, 2);
		CHECK_EQ(sb.lastNo, 1);
		CHECK_EQ(sb.lastData, 0x33);
		CHECK_EQ(c.read32(0xF8000000), 0x00880088);
	}

	// 書き込み専用の8ビット幅デバイス（HuC6230）。読むと0で、デバイスは呼ばれない。書き込みは下位バイト
	{
		Core c;
		RegProbe sb;
		c.attachReg(BUSDEV_C6230, &sb);
		sb.value = 0x7788;
		CHECK_EQ(c.in8(0x102), 0);
		CHECK_EQ(c.in16(0x104), 0);
		CHECK_EQ(sb.reads, 0);
		c.out8(0x104, 0x12);
		CHECK_EQ(sb.lastNo, 2);
		c.out16(0x106, 0x1234);
		CHECK_EQ(sb.lastNo, 3);
		CHECK_EQ(sb.lastData, 0x34);
		c.out8(0x103, 0x56);					// 奇数は届かない
		CHECK_EQ(sb.writes, 2);
		CHECK_EQ(c.errorCount(), 0);
	}

	// AR/DR のデバイス
	const struct { BusDevice dev; u32 base; } ardr[] = {
		{ BUSDEV_C6261, 0x300 }, { BUSDEV_C6270A, 0x400 }, { BUSDEV_C6270B, 0x500 }, { BUSDEV_C6272, 0x600 }
	};
	for (int i = 0; i < 4; i++) {
		Core c;
		Recorder rec;
		c.setErrorHandler(&rec);
		ArDrProbe p[4];
		for (int k = 0; k < 4; k++) CHECK(c.attachArDr(ardr[k].dev, &p[k]));
		u32 base = ardr[i].base;
		ArDrProbe *d = &p[i];
		d->value = 0x2000;
		// +0 は書くとAR、読むとSR。+4 がDR。+2、+6 が High
		c.out16(base + 0, 0x0012);
		CHECK_EQ(d->last, ArDrProbe::AR);
		CHECK_EQ(d->lastPart, 0);
		CHECK_EQ(d->lastData, 0x12);
		CHECK_EQ(c.in16(base + 0), 0x2000);
		CHECK_EQ(d->last, ArDrProbe::SR);
		c.out16(base + 2, 0x0034);
		CHECK_EQ(d->last, ArDrProbe::AR);
		CHECK_EQ(d->lastPart, 1);
		CHECK_EQ(c.in16(base + 2), 0x2001);
		CHECK_EQ(d->lastPart, 1);
		c.out16(base + 4, 0xBEEF);
		CHECK_EQ(d->last, ArDrProbe::DRW);
		CHECK_EQ(d->lastPart, 0);
		CHECK_EQ(d->lastData, 0xBEEF);
		CHECK_EQ(c.in16(base + 4), 0x2000);
		CHECK_EQ(d->last, ArDrProbe::DRR);
		CHECK_EQ(c.in16(base + 6), 0x2001);
		CHECK_EQ(d->lastPart, 1);
		// 32ビットは16ビット2回（Low、High の順）
		d->calls = 0;
		CHECK_EQ(c.in32(base + 4), 0x20012000);
		CHECK_EQ(d->calls, 2);
		c.out32(base + 4, 0xAABBCCDD);
		CHECK_EQ(d->calls, 4);
		CHECK_EQ(d->lastPart, 1);
		CHECK_EQ(d->lastData, 0xAABB);
		// メモリ空間のイメージ
		CHECK_EQ(c.read16(0x80000000 + base + 4), 0x2000);
		// 区画の +8 以降は Reserved
		d->calls = 0;
		CHECK_EQ(c.in16(base + 8), 0);
		c.out16(base + 0xFE, 1);
		CHECK_EQ(d->calls, 0);
		CHECK_EQ(rec.list.size(), 2);
		CHECK_EQ(rec.list[0].reason, BUSERR_RESERVED_IO);
		// ほかのデバイスは触られていない
		for (int k = 0; k < 4; k++) if (k != i) CHECK_EQ(p[k].calls, 0);
	}
	// 16ビット幅のデバイスへの8ビット。16ビットのレーンにする
	{
		Core c;
		ArDrProbe nt;
		c.attachArDr(BUSDEV_C6261, &nt);
		nt.value = 0xBEEF;
		CHECK_EQ(c.in8(0x304), 0xEF);
		CHECK_EQ(c.in8(0x305), 0xBE);
		c.out8(0x305, 0x7E);
		CHECK(nt.last == ArDrProbe::DRW);
		CHECK_EQ(nt.lastData, 0x7E00);
		c.out8(0x304, 0x7E);
		CHECK_EQ(nt.lastData, 0x007E);
	}

	// メモリ型の領域（HuC6273 のテクスチャバッファ）。64Kバイトと128Kバイト
	{
		Core c;
		Recorder rec;
		c.setErrorHandler(&rec);
		MemProbe tp, tu;
		CHECK(c.attachMem(BUSDEV_C6273_TBP, &tp));
		CHECK(c.attachMem(BUSDEV_C6273_TBU, &tu));
		c.out16(0x510010, 0x1234);
		CHECK_EQ(tp.lastOffset, 0x10);
		CHECK_EQ(tp.lastData, 0x1234);
		CHECK_EQ(c.in16(0x51FFFE), 0x7FFF);
		CHECK_EQ(tp.lastOffset, 0xFFFE);
		CHECK_EQ(c.in32(0x51FFFC), 0x7FFF7FFE);
		c.out16(0x53FFFE, 0x5678);
		CHECK_EQ(tu.lastOffset, 0x1FFFE);
		CHECK_EQ(c.read16(0x80520000), 0);
		CHECK_EQ(tu.lastOffset, 0);
		CHECK_EQ(tp.calls, 4);
		CHECK_EQ(c.in16(0x540000), 0);			// 領域の外
		CHECK_EQ(rec.list.size(), 1);
		CHECK_EQ(rec.list[0].reason, BUSERR_RESERVED_IO);
	}

	// 口の種類が合わない attach は、何もせず false。nullptr で外せる
	{
		Core c;
		RegProbe r;
		ArDrProbe a;
		MemProbe m;
		CHECK(!c.attachReg(BUSDEV_C6261, &r));
		CHECK(!c.attachReg(BUSDEV_C6273_TBP, &r));
		CHECK(!c.attachArDr(BUSDEV_C6230, &a));
		CHECK(!c.attachArDr(BUSDEV_NONE, &a));
		CHECK(!c.attachMem(BUSDEV_C6273, &m));
		CHECK(!c.attachReg(BUSDEV_NONE, &r));
		CHECK(!c.attachReg(BUSDEV_COUNT, &r));
		CHECK_EQ(c.in16(0x300), 0);
		CHECK_EQ(c.errorCount(), 1);			// 未接続のまま
		CHECK(c.attachReg(BUSDEV_C6230, &r));
		c.out8(0x100, 1);
		CHECK_EQ(r.writes, 1);
		CHECK(c.attachReg(BUSDEV_C6230, nullptr));
		c.out8(0x100, 1);
		CHECK_EQ(r.writes, 1);
		CHECK_EQ(c.errorCount(), 2);
	}

	// 区画のおわり（次の区画との境界）
	{
		Core d;
		ArDrProbe a, c;
		d.attachArDr(BUSDEV_C6270A, &a);
		d.attachArDr(BUSDEV_C6270B, &c);
		d.out16(0x406, 1);
		CHECK_EQ(a.calls, 1);
		d.out16(0x500, 2);
		CHECK_EQ(c.last, ArDrProbe::AR);
		CHECK_EQ(a.calls, 1);
		// Reserved と未接続は読み出し0、書き込みは捨てる
		CHECK_EQ(d.in16(0x800), 0);
		CHECK_EQ(d.in16(0x1000), 0);
		CHECK_EQ(d.in16(0x400100), 0);
		CHECK_EQ(d.in16(0x700000), 0);
		CHECK_EQ(d.in16(0x100), 0);			// HuC6230 未接続
		d.out16(0x800, 1);
		d.out16(0xD00, 1);
		CHECK_EQ(a.calls, 1);
		CHECK_EQ(c.calls, 1);
	}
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
	// I/O は固定。デバイスへの1回のアクセスが4（16ビットのアクセスは、幅に関係なく1回）
	ArDrProbe nt;
	RegProbe sb, ext;
	b.attachArDr(BUSDEV_C6261, &nt);
	b.attachReg(BUSDEV_C6230, &sb);
	b.attachReg(BUSDEV_EXT_IO, &ext);
	b.in16(0x300);
	CHECK_EQ(b.waitCycles(), 4);
	b.in32(0x300);
	CHECK_EQ(b.waitCycles(), 8);
	b.in8(0x301);
	CHECK_EQ(b.waitCycles(), 4);
	b.out16(0x100, 1);
	CHECK_EQ(b.waitCycles(), 4);				// 8ビット幅のデバイスも、16ビットで1回
	b.in32(0x100);
	CHECK_EQ(b.waitCycles(), 8);
	b.in8(0x101);
	CHECK_EQ(b.waitCycles(), 4);
	b.out16(0x400000, 1);						// 拡張バスは2 
	CHECK_EQ(b.waitCycles(), 2);
	b.in32(0x400000);
	CHECK_EQ(b.waitCycles(), 4);
	b.read16(0x80000300);						// メモリ空間のI/Oイメージも同じ 
	CHECK_EQ(b.waitCycles(), 4);
	b.in16(0x800);								// Reserved は待たない 
	CHECK_EQ(b.waitCycles(), 0);
}

// SCU、PTC、拡張I/O は open。取り付けがなければ、実機で読んだ値を返して、バスエラーにしない
static void testOpen()
{
	puts("open");
	Core b;
	Recorder r;
	b.setErrorHandler(&r);

	// 実機で読んだ範囲（16バイト）。SCU、PTC は 0、拡張I/O は FF
	for (u32 i = 0; i < 16; i += 2) {
		CHECK_EQ(b.in16(0x720 + i), 0x0000);
		CHECK_EQ(b.in16(0x730 + i), 0x0000);
		CHECK_EQ(b.in16(0x400000 + i), 0xFFFF);
		CHECK_EQ(b.read16(0x80000720u + i), 0x0000);
		CHECK_EQ(b.read16(0x80400000u + i), 0xFFFF);
	}
	// 区画の端まで。バイトと32ビットも
	CHECK_EQ(b.in16(0x72E), 0);
	CHECK_EQ(b.in16(0x73E), 0);
	CHECK_EQ(b.in16(0x4000FE), 0xFFFF);
	CHECK_EQ(b.read8(0x80400001u), 0xFF);
	CHECK_EQ(b.read8(0x80000721u), 0x00);
	CHECK_EQ(b.in32(0x400000), 0xFFFFFFFFu);
	CHECK_EQ(b.in32(0x720), 0);
	CHECK_EQ(b.errorCount(), 0);

	// 書き込みは捨てる
	b.out16(0x720, 0x1234);
	b.out16(0x736, 0x1234);
	b.out16(0x400000, 0x1234);
	b.write8(0x80400003u, 0x12);
	CHECK_EQ(b.in16(0x720), 0);
	CHECK_EQ(b.in16(0x400000), 0xFFFF);
	CHECK_EQ(b.errorCount(), 0);

	// 区画の外は、これまでどおり Reserved
	b.in16(0x740);
	CHECK_EQ(b.errorCount(), 1);
	b.in16(0x400100);
	CHECK_EQ(b.errorCount(), 2);

	// open でないデバイスは、取り付けがなければバスエラー（ほかのシステム領域）
	b.in16(0x700);
	CHECK_EQ(b.errorCount(), 3);
	b.in16(0xD00);
	CHECK_EQ(b.errorCount(), 4);

	// 取り付ければ、その口が優先
	RegProbe p;
	p.value = 0x1234;
	CHECK(b.attachReg(BUSDEV_SCU, &p));
	CHECK_EQ(b.in16(0x720), 0x1234);
	CHECK_EQ(p.reads, 1);
	b.out16(0x720, 1);
	CHECK_EQ(p.writes, 1);
	// 外すと、また open
	CHECK(b.attachReg(BUSDEV_SCU, nullptr));
	CHECK_EQ(b.in16(0x720), 0);
	CHECK_EQ(b.errorCount(), 4);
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
		{ false, 0x700, BUSERR_NOT_ATTACHED },			// 拡張バスリセット 
		{ false, 0x800, BUSERR_RESERVED_IO },
		{ false, 0xBFF, BUSERR_RESERVED_IO },
		{ false, 0xC00, BUSERR_NOT_ATTACHED },			// システム制御 
		{ false, 0xD00, BUSERR_NOT_ATTACHED },			// システム制御（REFMASK）
		{ false, 0xDFE, BUSERR_NOT_ATTACHED },
		{ false, 0x740, BUSERR_RESERVED_IO },
		{ false, 0x7FE, BUSERR_RESERVED_IO },
		{ false, 0xE00, BUSERR_NOT_ATTACHED },			// 割り込みコントローラ 
		{ false, 0xF00, BUSERR_NOT_ATTACHED },			// タイマ 
		{ false, 0x1000, BUSERR_RESERVED_IO },
		{ false, 0x400100, BUSERR_RESERVED_IO },
		{ false, 0x500000, BUSERR_NOT_ATTACHED },		// HuC6273 
		{ false, 0x50FFFE, BUSERR_NOT_ATTACHED },
		{ false, 0x510000, BUSERR_NOT_ATTACHED },		// テクスチャバッファ（パック）
		{ false, 0x51FFFE, BUSERR_NOT_ATTACHED },
		{ false, 0x520000, BUSERR_NOT_ATTACHED },		// テクスチャバッファ（アンパック）
		{ false, 0x53FFFE, BUSERR_NOT_ATTACHED },
		{ false, 0x540000, BUSERR_RESERVED_IO },
		{ false, 0x5FFFFE, BUSERR_RESERVED_IO },
		{ false, 0x600000, BUSERR_RESERVED_IO },
		{ false, 0x40000000, BUSERR_RESERVED_IO },		// I/O空間の外 
		{ false, 0x7FFFFFFE, BUSERR_RESERVED_IO },
		{ false, 0x80000300, BUSERR_NOT_ATTACHED },		// I/O空間のイメージ 
		{ false, 0x80000800, BUSERR_RESERVED_IO },
		{ false, 0xC0000000, BUSERR_RESERVED_IO },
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

static void testPio()
{
	puts("debugger pio");
	Core b;
	RegProbe pio;
	CHECK(b.attachReg(BUSDEV_PIO, &pio));
	pio.value = 0x5A;
	CHECK_EQ(b.read8(0xF8000000), 0x5A);
	CHECK_EQ(pio.lastNo, 0);
	CHECK_EQ(b.read8(0xF8000002), 0x5A);
	CHECK_EQ(pio.lastNo, 1);
	b.write8(0xF8000004, 0x33);
	CHECK_EQ(pio.lastNo, 2);
	CHECK_EQ(pio.lastData, 0x33);
	CHECK_EQ(b.waitCycles(), 12);				// 3回、4ずつ
	b.write16(0xF8000002, 0x1234);				// 8ビット幅なので、1回で下位バイトだけ
	CHECK_EQ(pio.lastNo, 1);
	CHECK_EQ(pio.lastData, 0x34);
	CHECK_EQ(pio.writes, 2);
	CHECK_EQ(b.waitCycles(), 4);
	b.write8(0xF8000007, 0x55);					// 奇数アドレスは届かない
	CHECK_EQ(pio.writes, 2);
	CHECK_EQ(b.errorCount(), 0);
	CHECK_EQ(b.read16(0xF8000006), 0x5A);		// 資料にない3番も範囲内（CAUTION）
	CHECK_EQ(pio.lastNo, 3);
	// I/O空間には無い。窓の外は Reserved
	b.in8(0x0);
	CHECK_EQ(b.errorCount(), 1);
	b.read8(0xF8000008);
	CHECK_EQ(b.errorCount(), 2);
	CHECK_EQ(pio.reads, 3);
}

static void testWindow()
{
	puts("bit string window");
	const struct { BusDevice dev; u32 rd; u32 wr; } w[] = {
		{ BUSDEV_C6261, 0xA0000000, 0xB0000000 }, { BUSDEV_C6270A, 0xA4000000, 0xB4000000 },
		{ BUSDEV_C6270B, 0xA8000000, 0xB8000000 }, { BUSDEV_C6272, 0xAC000000, 0xBC000000 }
	};
	for (int i = 0; i < 4; i++) {
		Core c;
		Recorder rec;
		c.setErrorHandler(&rec);
		ArDrProbe p[4];
		for (int k = 0; k < 4; k++) CHECK(c.attachArDr(w[k].dev, &p[k]));
		ArDrProbe *d = &p[i];
		bool is6272 = (w[i].dev == BUSDEV_C6272);
		d->value = 0x3000;

		// 読み出しは DR。窓の中のアドレスは見ない
		CHECK_EQ(c.read16(w[i].rd), 0x3000);
		CHECK(d->last == ArDrProbe::DRR);
		CHECK_EQ(d->lastPart, 0);
		CHECK_EQ(c.read16(w[i].rd + 0x3FFFFFC), 0x3000);
		CHECK_EQ(d->lastPart, 0);
		CHECK_EQ(c.read16(w[i].rd + 0x1234), 0x3000);
		CHECK_EQ(c.waitCycles(), 12);

		// bit1=1 は、HuC6272 だけが DR の High
		CHECK_EQ(c.read16(w[i].rd + 2), is6272 ? 0x3001 : 0x3000);
		CHECK_EQ(d->lastPart, is6272 ? 1 : 0);
		CHECK_EQ(c.waitCycles(), 4);

		// 32ビットは16ビット2回（下位が先）。DR を2回。6272 は Low、High
		d->calls = 0;
		u32 v = c.read32(w[i].rd + 0x100);
		CHECK_EQ(d->calls, 2);
		CHECK_EQ(v, is6272 ? 0x30013000u : 0x30003000u);
		CHECK_EQ(c.waitCycles(), 8);

		// 書き込み
		c.write16(w[i].wr, 0xBEEF);
		CHECK(d->last == ArDrProbe::DRW);
		CHECK_EQ(d->lastPart, 0);
		CHECK_EQ(d->lastData, 0xBEEF);
		c.write32(w[i].wr + 0x40, 0xAABBCCDD);
		CHECK_EQ(d->lastPart, is6272 ? 1 : 0);
		CHECK_EQ(d->lastData, 0xAABB);
		CHECK_EQ(d->calls, 5);
		CHECK_EQ(c.waitCycles(), 12);

		// 8ビットは16ビット幅と同じレーン
		d->value = 0x7788;
		CHECK_EQ(c.read8(w[i].rd), 0x88);
		CHECK_EQ(c.read8(w[i].rd + 1), 0x77);
		c.write8(w[i].wr + 1, 0x5A);
		CHECK_EQ(d->lastData, 0x5A00);
		c.write8(w[i].wr, 0x5A);
		CHECK_EQ(d->lastData, 0x005A);

		// ほかのデバイスは触られていない。バスエラーもない
		for (int k = 0; k < 4; k++) if (k != i) CHECK_EQ(p[k].calls, 0);
		CHECK_EQ(rec.list.size(), 0);

		// 向きが逆は Reserved。デバイスは呼ばれない
		int n = d->calls;
		CHECK_EQ(c.read16(w[i].wr), 0);
		c.write16(w[i].rd, 1);
		CHECK_EQ(d->calls, n);
		CHECK_EQ(rec.list.size(), 2);
		CHECK_EQ(rec.list[0].reason, BUSERR_RESERVED_MEM);
		CHECK_EQ(rec.list[1].reason, BUSERR_RESERVED_MEM);
		CHECK(rec.list[1].write);
	}

	// 取り付けのない窓は NOT_ATTACHED。つながっているデバイスだけが動く
	{
		Core c;
		Recorder rec;
		c.setErrorHandler(&rec);
		ArDrProbe b;
		CHECK(c.attachArDr(BUSDEV_C6270B, &b));
		CHECK_EQ(c.read16(0xA4000000), 0);
		c.write32(0xB0000000, 1);
		CHECK_EQ(rec.list.size(), 2);
		CHECK_EQ(rec.list[0].reason, BUSERR_NOT_ATTACHED);
		CHECK_EQ(rec.list[1].reason, BUSERR_NOT_ATTACHED);
		CHECK_EQ(c.read16(0xA8000000), 0);
		CHECK_EQ(b.calls, 1);
		CHECK_EQ(rec.list.size(), 2);
		// 窓の外。AC00_0000 の次の B000_0000 は、ライト側の 6261
		CHECK_EQ(c.read16(0xC0000000), 0);
		CHECK_EQ(rec.list.size(), 3);
		CHECK_EQ(rec.list[2].reason, BUSERR_RESERVED_MEM);
	}
}

int main()
{
	testRam();
	testRom();
	testWithCpu();
	testErrors();
	testIo();
	testWait();
	testOpen();
	testDecode();
	testPio();
	testWindow();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
