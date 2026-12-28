//--------------------------------------------------------------------------------------------------
// File		: test_c6271.cpp
// Desc		: RAINBOW（c6271）の単体テスト。RLE のブロックの受け取り
//			: データの形は、実機で表示できたデータと同じ（中身は、テストの中で作る）
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
#include <vector>
#include "emu/c6271/c6271_core.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

class RastProbe : public IRainRasterizer {
public:
	RastProbe() : blocks(0), kind(0), pltBits(0) { }
	s32 dispatch() override { return (0); }
	void latchRaster(const RASTER *) override { }
	void latchBlock(s32, const BLOCK *b) override {
		blocks++;
		kind = b->kind;
		pltBits = b->pltBits;
		rle.assign(b->rle, b->rle + b->rleSize);
	}
	int blocks;
	u32 kind, pltBits;
	std::vector<u8> rle;
};
class BusProbe : public IKbus {
public:
	u32 fetch() override { return (word); }
	u32 signal() override { return (KBUS_SIG_ACTIVE | KBUS_SIG_KICK); }
	u32 word;
};

// バイト列を送って、16ラスター進める。受け取ったバイト数を返す 
static size_t Send(c6271::Core *c, const std::vector<u8> &d)
{
	BusProbe bus;
	size_t pos = 0;
	while ((pos + 1 < d.size()) && c->reqr()) {
		bus.word = d[pos] | (d[pos + 1] << 8);
		pos += 2;
		c->onTransfer(&bus);
	}
	for (s32 i = 0; i < 16; i++) {
		c->onTick(&bus);
	}
	return (pos);
}
static void Start(c6271::Core *c)
{
	BusProbe bus;
	bus.word = 0;
	c->reset();
	c->writeReg(C6271_REG_CR, C6271_CR_SRT);
	c->onTick(&bus);
}
// 128色の1ブロック。15行は 256 画素、最後の行は、いろいろな連続数で 256 画素 
static std::vector<u8> MakeBlock(const std::vector<u8> &lastLine)
{
	std::vector<u8> d = { 0xff, 0xf3, 0x00, 0x00 };
	for (s32 i = 0; i < 15; i++) {
		d.insert(d.end(), { 0x20, 0xff, 0x00 });
	}
	d.insert(d.end(), lastLine.begin(), lastLine.end());
	d.resize(((d.size() + 1) & ~(size_t)1) + 8, 0);
	return (d);
}

int main()
{
	RastProbe r;
	c6271::Core c(&r);

	puts("rle");
	Start(&c);
	// 1画素のあと、連続数のバイトが FE（255 画素） 
	Send(&c, MakeBlock({ 0x41, 0x42, 0xfe }));
	CHECK_EQ(r.blocks, 1);
	CHECK_EQ(r.kind, IRainRasterizer::KIND_RLE);
	CHECK_EQ(r.pltBits, 7);
	CHECK_EQ(r.rle.size(), 15 * 3 + 3);
	CHECK(!c.invalid());

	puts("rle short");		// 1画素足りない。表示されない 
	Start(&c);
	r.blocks = 0;
	std::vector<u8> d = MakeBlock({ 0x41, 0x42, 0xfd });
	d.resize(d.size() - 8);
	Send(&c, d);
	CHECK_EQ(r.blocks, 0);
	CHECK(c.invalid());

	puts("header");			// 並びが逆のもの、知らない種類は、ヘッダーではない 
	Start(&c);
	d = MakeBlock({ 0x42, 0xff, 0x00 });
	d[0] = 0xf3;
	d[1] = 0xff;
	d[2] = 0x01;
	CHECK_EQ(Send(&c, d), d.size() & ~(size_t)1);
	CHECK_EQ(r.blocks, 0);
	CHECK(!c.invalid());

	printf("test_c6271: %d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
