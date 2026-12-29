//--------------------------------------------------------------------------------------------------
// File		: test_cde.cpp
// Desc		: .cde の読み込み（CdeMedia）の単体テスト。.cde も中身も、テストの中で作る
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "devices/cde/cde_media.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

#define	CDE_NAME	"test_cde.cde"
#define	FILE_PCM	"test_cde_a.bin"
#define	FILE_D1		"test_cde_1.bin"
#define	FILE_D2		"test_cde_2.bin"

static std::vector<u8> gImage;

static void Put(size_t pos, u32 value, u32 bytes)
{
	for (u32 i = 0; i < bytes; i++) {
		gImage[pos + i] = (u8)(value >> (i * 8));
	}
}
static void Begin()
{
	gImage.assign(0x100, 0);
	memcpy(gImage.data(), "CD Emulator control file", 24);
}
static void Add(u8 type, u8 tno, u8 index, u32 lba, u32 sectors, u32 kind, u32 size, const char *path)
{
	size_t p = gImage.size();
	gImage.resize(p + 0x100, 0);
	gImage[p + 1] = type;
	gImage[p + 2] = tno;
	gImage[p + 3] = index;
	Put(p + 0x04, lba, 4);
	Put(p + 0x08, sectors, 4);
	Put(p + 0x0c, kind, 2);
	Put(p + 0x14, size, 4);
	strcpy((char*)&gImage[p + 0x80], path);
}
static void WriteFile(const char *name, const std::vector<u8> &data)
{
	FILE *fp = fopen(name, "wb");
	if (fp) {
		fwrite(data.data(), 1, data.size(), fp);
		fclose(fp);
	}
}
static void End()
{
	u32 sum = 0;
	for (size_t i = 0; i < gImage.size(); i++) {
		sum += gImage[i];
	}
	gImage[0xfe] = (u8)(0 - sum);
	gImage[0xff] = (u8)sum;
	gImage.resize(gImage.size() + 0x100, 0);
	Put(gImage.size() - 0x100, 0xffffffff, 4);
	WriteFile(CDE_NAME, gImage);
}
static std::vector<u8> Pattern(size_t size, u8 seed)
{
	std::vector<u8> d(size);
	for (size_t i = 0; i < size; i++) {
		d[i] = (u8)(seed + i * 7 + (i >> 8));
	}
	return (d);
}

// オーディオ2セクター、ギャップ、データ3セクター（ファイル2つ）、ポストギャップ、仮想区間、オーディオ 
static void MakeDisc()
{
	WriteFile(FILE_PCM, Pattern(2352 * 2 - 100, 1));
	WriteFile(FILE_D1, Pattern(2048, 2));
	WriteFile(FILE_D2, Pattern(2048 + 10, 3));
	Begin();
	Add(0, 1, 1, 0, 2, 1, 2352 * 2 - 100, FILE_PCM);
	Add(0, 2, 0, 2, 75, 4, 0, "gap");
	Add(2, 2, 0, 77, 150, 4, 0, "gap");
	Add(2, 2, 1, 227, 1, 1, 2048, FILE_D1);
	Add(2, 2, 2, 228, 2, 1, 2048 + 10, ".\\" FILE_D2);
	Add(2, 2, 2, 230, 150, 4, 0, "gap");
	Add(0, 3, 0, 380, 150, 0, 0, "virtual");
	Add(0, 3, 1, 530, 2, 1, 2352 * 2 - 100, FILE_PCM);
	End();
}

static void testTracks()
{
	puts("tracks");
	MakeDisc();
	CdeMedia m;
	CHECK(!m.isLoaded());
	CHECK(m.load(CDE_NAME));
	CHECK(m.isLoaded());
	CHECK_EQ(m.sectorCount(), 532);
	CHECK_EQ(m.trackCount(), 3);
	ICdMedia::TRACK t;
	CHECK(m.trackInfo(0, &t));
	CHECK_EQ(t.startLba, 0);
	CHECK_EQ(t.length, 2);
	CHECK(!t.isData);
	CHECK(m.trackInfo(1, &t));
	CHECK_EQ(t.startLba, 227);
	CHECK_EQ(t.length, 153);		// ポストギャップまで 
	CHECK(t.isData);
	CHECK(m.trackInfo(2, &t));
	CHECK_EQ(t.startLba, 530);
	CHECK(!t.isData);
	CHECK(!m.trackInfo(3, &t));
}
static void testRead()
{
	puts("read");
	CdeMedia m;
	CHECK(m.load(CDE_NAME));
	u8 b[2048], zero[2048];
	memset(zero, 0, sizeof(zero));

	std::vector<u8> d1 = Pattern(2048, 2), d2 = Pattern(2048 + 10, 3);
	CHECK(m.readSector(227, b));
	CHECK(memcmp(b, d1.data(), 2048) == 0);
	CHECK(m.readSector(228, b));
	CHECK(memcmp(b, d2.data(), 2048) == 0);

	// ファイルの終わりから後ろは0 
	CHECK(m.readSector(229, b));
	CHECK(memcmp(b, d2.data() + 2048, 10) == 0);
	CHECK(memcmp(b + 10, zero, 2038) == 0);

	// 前のファイルに戻る 
	CHECK(m.readSector(227, b));
	CHECK(memcmp(b, d1.data(), 2048) == 0);

	// ギャップは0。オーディオと範囲外は読めない 
	CHECK(m.readSector(77, b));
	CHECK(memcmp(b, zero, 2048) == 0);
	CHECK(!m.readSector(0, b));
	CHECK(!m.readSector(2, b));
	CHECK(!m.readSector(532, b));

	// オーディオ 
	s16 a[C62EMU_CD_DA_FRAMES * 2];
	std::vector<u8> pcm = Pattern(2352 * 2 - 100, 1);
	CHECK(m.readAudio(1, a));
	CHECK_EQ((u16)a[0], pcm[2352] | (pcm[2353] << 8));
	CHECK_EQ((u16)a[1175], 0);
	CHECK(m.readAudio(380, a));		// 仮想区間は無音 
	CHECK_EQ((u16)a[0], 0);

	// データのセクターは、データがそのまま音になる。足りない分は無音 
	CHECK(m.readAudio(227, a));
	CHECK_EQ((u16)a[0], d1[0] | (d1[1] << 8));
	CHECK_EQ((u16)a[1023], d1[2046] | (d1[2047] << 8));
	CHECK_EQ((u16)a[1024], 0);
	CHECK(!m.readAudio(532, a));
}
static void testBroken()
{
	puts("broken");
	CdeMedia m;
	CHECK(!m.load("test_cde_none.cde"));
	CHECK(!m.isLoaded());

	// 印が違う 
	MakeDisc();
	gImage[0] = 'X';
	WriteFile(CDE_NAME, gImage);
	CHECK(!m.load(CDE_NAME));

	// 終わりのレコードがない 
	MakeDisc();
	gImage.resize(gImage.size() - 0x100);
	WriteFile(CDE_NAME, gImage);
	CHECK(!m.load(CDE_NAME));

	// 区間が続いていない 
	Begin();
	Add(2, 1, 1, 0, 1, 1, 2048, FILE_D1);
	Add(2, 1, 1, 5, 1, 1, 2048, FILE_D1);
	End();
	CHECK(!m.load(CDE_NAME));

	// トラック番号が飛んでいる 
	Begin();
	Add(2, 1, 1, 0, 1, 1, 2048, FILE_D1);
	Add(2, 3, 1, 1, 1, 1, 2048, FILE_D1);
	End();
	CHECK(!m.load(CDE_NAME));

	// 1つもない 
	Begin();
	End();
	CHECK(!m.load(CDE_NAME));
	CHECK_EQ(m.trackCount(), 0);

	// ファイルがなくても、ディスクとしては読める。そのセクターだけ失敗する 
	Begin();
	Add(2, 1, 1, 0, 1, 1, 2048, "test_cde_none.bin");
	Add(2, 1, 1, 1, 1, 1, 2048, FILE_D1);
	End();
	CHECK(m.load(CDE_NAME));
	u8 b[2048];
	CHECK(!m.readSector(0, b));
	CHECK(m.readSector(1, b));
}

int main()
{
	testTracks();
	testRead();
	testBroken();
	remove(CDE_NAME);
	remove(FILE_PCM);
	remove(FILE_D1);
	remove(FILE_D2);
	printf("test_cde: %d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
