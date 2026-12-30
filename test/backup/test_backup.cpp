//--------------------------------------------------------------------------------------------------
// File		: test_backup.cpp
// Desc		: バックアップメモリのファイルと、ホストの役（PioHost）の単体テスト
//--------------------------------------------------------------------------------------------------
#include "debug/pio_host.h"
#include "devices/backup/backup_file.h"
#include "emu/pio/pio_core.h"
#include <stdio.h>
#include <string.h>
#include <vector>

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// ボードの待機中の制御レジスタ（応答 1、ビット5 が 1）
#define	BOARD_IDLE	(PIO_CTRL_ACK | PIO_CTRL_B5)
#define	TEST_FILE	"test_backup.tmp"

typedef std::vector<u8>	BYTES;

// ボード上のプログラムの代わり
static bool BoardSend(pio::Core *c, const BYTES &d)
{
	for (size_t i = 0; i < d.size(); i++) {
		if (c->readReg(PIO_REG_CTRL) & PIO_CTRL_OBF) {
			return (false);
		}
		c->writeReg(PIO_REG_DATA_OUT, d[i]);
	}
	return (true);
}
static BYTES BoardRecv(pio::Core *c, size_t max)
{
	BYTES r;
	while ((r.size() < max) && !(c->readReg(PIO_REG_CTRL) & PIO_CTRL_STB)) {
		r.push_back((u8)c->readReg(PIO_REG_DATA_IN));
		c->writeReg(PIO_REG_CTRL, PIO_CTRL_B5);
		c->writeReg(PIO_REG_CTRL, BOARD_IDLE);
	}
	return (r);
}
static BYTES Request(u8 no, u8 fh, u32 value, const BYTES &rest = BYTES())
{
	BYTES b = { no, fh, (u8)value, (u8)(value >> 8), (u8)(value >> 16), (u8)(value >> 24) };
	b.insert(b.end(), rest.begin(), rest.end());
	return (b);
}
static BYTES Word(u32 v)
{
	return (BYTES({ (u8)v, (u8)(v >> 8), (u8)(v >> 16), (u8)(v >> 24) }));
}
// 頼んで、その場で返ってきたもの
static BYTES Ask(pio::Core *c, const BYTES &request)
{
	CHECK(BoardSend(c, request));
	return (BoardRecv(c, 100000));
}
static BYTES HostRecv(PioHost *h)
{
	BYTES r;
	u8 b[7];
	u32 n;
	while ((n = h->recv(b, sizeof(b))) != 0) {
		r.insert(r.end(), b, b + n);
	}
	return (r);
}

static void testFile()
{
	puts("file");
	static const u32 sizes[] = { 32, 64, 128, 256, 512, 1024, 2048, 4096, 8192 };
	for (u32 i = 0; i < 9; i++) {
		remove(TEST_FILE);
		BackupFile f;
		CHECK(f.open(TEST_FILE, BackupFile::KIND_CARD, sizes[i]));
		CHECK_EQ(f.size(), sizes[i] * 1024);
		u8 b[132];
		f.read(0, b, sizeof(b));
		CHECK(memcmp(b + 3, "PCFXCard", 8) == 0);
		u32 sectors = b[19] | (b[20] << 8);
		if (sectors == 0) {
			sectors = b[32] | (b[33] << 8) | (b[34] << 16);
		}
		CHECK_EQ(sectors * 128, sizes[i] * 1024);
		CHECK_EQ(b[128], 0xF9);
		CHECK_EQ(b[131], (sizes[i] >= 1024) ? 0xFF : 0x00);
	}

	// 書いたものが残る。作り直さない
	remove(TEST_FILE);
	{
		BackupFile f;
		CHECK(f.open(TEST_FILE, BackupFile::KIND_SRAM, 32));
		u8 b[3] = { 1, 2, 3 };
		CHECK(f.write(32765, b, 3));
		BackupFile g;		// 閉じる前でも、もうファイルにある
		CHECK(g.open(TEST_FILE, BackupFile::KIND_SRAM, 32));
		u8 r[4];
		g.read(32764, r, 4);
		CHECK((r[0] == 0) && (r[1] == 1) && (r[2] == 2) && (r[3] == 3));
	}
	BackupFile f;
	CHECK(f.open(TEST_FILE, BackupFile::KIND_CARD, 128));
	CHECK_EQ(f.size(), 32768);

	// おかしなもの
	f.close();
	remove(TEST_FILE);
	CHECK(!f.open(TEST_FILE, BackupFile::KIND_CARD, 100));
	FILE *fp = fopen(TEST_FILE, "rb");
	CHECK(fp == nullptr);
	CHECK(!f.open("no_such_dir/" TEST_FILE, BackupFile::KIND_CARD, 128));
	fp = fopen(TEST_FILE, "wb");
	fputs("abc", fp);
	fclose(fp);
	CHECK(!f.open(TEST_FILE, BackupFile::KIND_CARD, 128));
	fp = fopen(TEST_FILE, "rb");
	CHECK_EQ(fgetc(fp), 'a');		// 上書きしない
	fclose(fp);
	remove(TEST_FILE);
}

static void testAlone()
{
	puts("alone");
	pio::Core c;
	PioHost h(&c);
	BackupFile f;
	remove(TEST_FILE);
	CHECK(f.open(TEST_FILE, BackupFile::KIND_SRAM, 32));
	h.setBackup(0, &f);
	c.reset();
	c.writeReg(PIO_REG_CTRL, BOARD_IDLE);

	// 位置の移動
	CHECK(Ask(&c, Request(0x87, 0, 0, { 2 })) == Word(32768));
	CHECK(Ask(&c, Request(0x87, 0, 1, { 2 })) == Word(0xFFFFFFFF));
	CHECK(Ask(&c, Request(0x87, 0, (u32)-2, { 1 })) == Word(32766));
	CHECK(Ask(&c, Request(0x87, 0, (u32)-1, { 0 })) == Word(0xFFFFFFFF));
	CHECK(Ask(&c, Request(0x87, 0, 0, { 3 })) == Word(0xFFFFFFFF));

	// 終わりを超える書き込みと読み込み
	CHECK(Ask(&c, Request(0x86, 0, 3, { 7, 8, 9 })) == Word(2));
	CHECK(Ask(&c, Request(0x87, 0, 32765, { 0 })) == Word(32765));
	CHECK(Ask(&c, Request(0x85, 0, 5)) == BYTES({ 0, 7, 8, 0, 0, 3, 0, 0, 0 }));

	// ないもの
	CHECK(Ask(&c, Request(0x87, 1, 0, { 0 })) == Word(0xFFFFFFFF));
	CHECK(Ask(&c, Request(0x86, 1, 1, { 7 })) == Word(0xFFFFFFFF));
	CHECK(Ask(&c, Request(0x85, 2, 2)) == BYTES({ 0, 0, 0xFF, 0xFF, 0xFF, 0xFF }));

	// ほかのリクエスト。止まらずに、次に進める
	CHECK(Ask(&c, { 0x80, 3, 0, 0, 0, 0x85, 0x86, 0x87 }).empty());
	CHECK(Ask(&c, { 0x81, 0x85 }).empty());
	CHECK(Ask(&c, { 0x83, 1, 0, 0, 0, 'A', 2, 0, 0, 0, 'r', 'b' }) == BYTES({ 0xFF }));
	CHECK(Ask(&c, { 0x84, 2 }).empty());
	CHECK(Ask(&c, { 0x88, 0x01, 0x8A }).empty());
	CHECK_EQ(Ask(&c, { 0x89 }).size(), 4);
	CHECK_EQ(Ask(&c, { 0x82 }).size(), 1);
	CHECK(Ask(&c, Request(0x87, 0, 5, { 0 })) == Word(5));

	// 途中でリセット
	CHECK(Ask(&c, { 0x86, 0, 9, 0 }).empty());
	c.reset();
	c.writeReg(PIO_REG_CTRL, BOARD_IDLE);
	CHECK(Ask(&c, Request(0x87, 0, 0, { 1 })) == Word(0));

	// 長すぎるものは、切れ目が分からなくなったとみなす。流れが止まったら、元に戻る
	CHECK(Ask(&c, Request(0x86, 0, 0x7FFFFFFF)).empty());
	CHECK(Ask(&c, Request(0x87, 0, 1, { 0 })).empty());
	h.update();
	CHECK(Ask(&c, Request(0x87, 0, 1, { 0 })).empty());
	h.update();
	h.update();
	CHECK(Ask(&c, Request(0x87, 0, 1, { 0 })) == Word(1));
	f.close();
	remove(TEST_FILE);
}

static void testDebugger()
{
	puts("debugger");
	pio::Core c;
	PioHost h(&c);
	BackupFile f;
	remove(TEST_FILE);
	CHECK(f.open(TEST_FILE, BackupFile::KIND_SRAM, 32));
	h.setBackup(0, &f);
	c.reset();
	c.writeReg(PIO_REG_CTRL, BOARD_IDLE);
	const BYTES seek = Request(0x87, 0, 9, { 0 });

	// 途中のリクエストは、答え終わってから、デバッガに渡し始める
	CHECK(BoardSend(&c, BYTES(seek.begin(), seek.begin() + 3)));
	h.attach();
	CHECK(BoardSend(&c, BYTES(seek.begin() + 3, seek.end())));
	CHECK(BoardRecv(&c, 100) == Word(9));
	CHECK(HostRecv(&h).empty());

	// 止まっている間は、そのまま
	CHECK(Ask(&c, seek).empty());
	CHECK(HostRecv(&h) == seek);

	// 動いている間は、バックアップメモリへのものだけ答える
	h.startProgram();
	CHECK(Ask(&c, seek) == Word(9));
	const BYTES other = Request(0x87, 2, 9, { 0 });
	const BYTES text = { 0x80, 2, 0, 0, 0, 0x87, 0x00 };
	CHECK(Ask(&c, other).empty());
	CHECK(Ask(&c, text).empty());
	CHECK(Ask(&c, seek) == Word(9));
	BYTES want(other);
	want.insert(want.end(), text.begin(), text.end());
	CHECK(HostRecv(&h) == want);

	// 止まったら、またそのまま
	CHECK(Ask(&c, { 0x01 }).empty());
	CHECK(Ask(&c, seek).empty());
	want = { 0x01 };
	want.insert(want.end(), seek.begin(), seek.end());
	CHECK(HostRecv(&h) == want);

	// 動いている間に切れたら、すぐに引き継ぐ。止まっている間なら、流れが止まるまで待つ
	h.startProgram();
	h.detach();
	CHECK(Ask(&c, seek) == Word(9));
	h.attach();
	h.detach();
	CHECK(Ask(&c, seek).empty());
	h.update();
	h.update();
	CHECK(Ask(&c, seek) == Word(9));
	f.close();
	remove(TEST_FILE);
}

int main()
{
	testFile();
	testAlone();
	testDebugger();
	printf("%d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
