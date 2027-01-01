//--------------------------------------------------------------------------------------------------
// File		: test_scsi_cdrom.cpp
// Desc		: CD-ROM ドライブ（scsi::Cdrom）の単体テスト。KING の代わりに、バスの線を直接動かす
//			: 本物のドライブではなく、当時の CD エミュレータの動き（NXCD98.TXT 3.3）になっていることを確かめる
//--------------------------------------------------------------------------------------------------
#include <stdio.h>
#include <string.h>
#include <vector>
#include "emu/scsi/scsi_cdrom.h"

using namespace c62emu;

static int gFail = 0, gCount = 0;
#define CHECK(cond) do { gCount++; if (!(cond)) { gFail++; printf("  NG %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { gCount++; u32 _a = (u32)(a), _b = (u32)(b); \
	if (_a != _b) { gFail++; printf("  NG %s:%d  %s = %08X, expected %08X\n", __FILE__, __LINE__, #a, _a, _b); } } while (0)

// トラック1=オーディオ 0〜99、ギャップ、トラック2=データ 200〜299。セクターの先頭に LBA を入れて返す 
class Disc : public ICdMedia {
public:
	bool isLoaded() override { return (true); }
	u32 sectorCount() override { return (300); }
	u32 trackCount() override { return (2); }
	bool trackInfo(u32 t, TRACK *i) override {
		if (t > 1) {
			return (false);
		}
		i->startLba = t ? 200 : 0;
		i->length = 100;
		i->isData = (t == 1);
		return (true);
	}
	bool readSector(u32 lba, u8 *buf) override {
		memset(buf, 0, C62EMU_CD_USER_SIZE);
		buf[0] = (u8)lba;
		buf[1] = (u8)(lba >> 8);
		return (true);
	}
	bool readAudio(u32 lba, s16 *buf) override {
		for (s32 i = 0; i < C62EMU_CD_DA_FRAMES * 2; i++) {
			buf[i] = (s16)(lba + 1);
		}
		return (true);
	}
};

// 先読みを調べるための、長いディスク。全部がデータ 
class LongDisc : public Disc {
public:
	u32 sectorCount() override { return (1000); }
	u32 trackCount() override { return (1); }
	bool trackInfo(u32 t, TRACK *i) override {
		i->startLba = 0;
		i->length = 1000;
		i->isData = true;
		return (t == 0);
	}
};

// ドライブから出てきた音 
class Out : public ICdAudioOut {
public:
	Out() : frames(0), last(0) { }
	void writeCdAudio(const s16 *stereo, u32 n) override {
		frames += n;
		last = stereo[n * 2 - 1];
	}
	u32	frames;
	s32	last;
};

static u32 gLines = 0;		// Command の間に進んだ時間（H）

// コマンドを1つ送って、ステータスを返す。受け取ったデータは in に入る 
static u8 Command(scsi::Cdrom *cd, std::vector<u8> cdb, std::vector<u8> *in)
{
	in->clear();
	size_t pos = 0;
	u8 status = 0xff;
	cd->onBusChanged(C62EMU_SCSI_SIG_SEL, 1 << SCSI_CDROM_ID);
	cd->onBusChanged(0, 0);
	for (s32 i = 0; i < 1000000; i++) {		// 止まらないときのための上限。128 セクターで、約 26 万回 
		u32 sig = cd->driveSignals();
		if (!(sig & C62EMU_SCSI_SIG_BSY)) {
			break;
		}
		if (!(sig & C62EMU_SCSI_SIG_REQ)) {
			cd->process();
			gLines++;
			continue;
		}
		u8 out = 0;
		u32 phase = sig & (C62EMU_SCSI_SIG_MSG | C62EMU_SCSI_SIG_CD | C62EMU_SCSI_SIG_IO);
		if (phase == C62EMU_SCSI_SIG_CD) {
			out = (pos < cdb.size()) ? cdb[pos++] : 0;
		}
		else if (phase == C62EMU_SCSI_SIG_IO) {
			in->push_back(cd->driveData());
		}
		else if (phase == (C62EMU_SCSI_SIG_CD | C62EMU_SCSI_SIG_IO)) {
			status = cd->driveData();
		}
		cd->onBusChanged(sig | C62EMU_SCSI_SIG_ACK, out);
		cd->onBusChanged(cd->driveSignals(), 0);
	}
	return (status);
}

//--------------------------------------------------------------------------------------------------
// Wait
// Desc		: 指定したセクター数だけ、演奏を進める 
// Param	: ドライブ 
//			: セクター数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void Wait(scsi::Cdrom *cd, u32 sectors)
{
	// 1H あたり 2.80276 フレーム 
	u32 lines = (u32)((u64)sectors * C62EMU_CD_DA_FRAMES * 100000 / SCSI_CDROM_DA_FRAMES_PER_H_E5);
	for (u32 i = 0; i < lines; i++) {
		cd->process();
	}
}
//--------------------------------------------------------------------------------------------------
// testAudio
// Desc		: CD-DA の演奏と、演奏位置を調べる命令 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void testAudio()
{
	Disc disc;
	Out out;
	scsi::Cdrom cd(SCSI_CDROM_ID, &disc);
	cd.setAudioOut(&out);
	std::vector<u8> in;
	Command(&cd, {0, 0, 0, 0, 0, 0}, &in);		// ユニットアテンション 

	const std::vector<u8> SUBQ = {0xdd, 10, 0, 0, 0, 0, 0, 0, 0, 0};
	const std::vector<u8> SUBCH = {0x42, 0, 0x40, 1, 0, 0, 0, 0, 16, 0};
	const std::vector<u8> SUBCH_MSF = {0x42, 2, 0x40, 1, 0, 0, 0, 0, 16, 0};

	puts("audio: stopped");
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in.size(), 10);
	CHECK_EQ(in[0], 3);
	CHECK_EQ(Command(&cd, {0x42, 0, 0, 0, 0, 0, 0, 0, 16, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in.size(), 4);			// ヘッダだけ 
	CHECK_EQ(in[1], 0x15);
	CHECK_EQ(in[3], 0);

	puts("audio: play msf");		// 0分2秒10 〜 0分3秒20 = LBA 10〜94 
	CHECK_EQ(Command(&cd, {0x47, 0, 0, 0, 2, 10, 0, 3, 20, 0}, &in), SCSI_STATUS_GOOD);
	Wait(&cd, 20);
	CHECK(out.last >= 29 && out.last <= 32);
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[0], 0);
	CHECK_EQ(in[1], 0x01);
	CHECK_EQ(in[2], 0x01);
	CHECK_EQ(in[3], 0x01);
	CHECK_EQ(in[5], 0x00);
	CHECK(in[6] >= 0x29 && in[6] <= 0x32);		// BCD 
	CHECK_EQ(in[8], 0x02);
	CHECK_EQ(in[9], in[6]);
	CHECK_EQ(Command(&cd, SUBCH, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in.size(), 16);
	CHECK_EQ(in[1], 0x11);
	CHECK_EQ(in[3], 12);
	CHECK_EQ(in[4], 1);
	CHECK_EQ(in[5], 0x10);
	CHECK_EQ(in[6], 1);
	CHECK(in[11] >= 29 && in[11] <= 32);
	CHECK_EQ(in[15], in[11]);
	CHECK_EQ(Command(&cd, SUBCH_MSF, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[10], 2);			// 0分2秒30 
	CHECK(in[11] >= 29 && in[11] <= 32);
	CHECK_EQ(in[14], 0);			// 0分0秒30 

	puts("audio: pause");
	CHECK_EQ(Command(&cd, {0x4b, 0, 0, 0, 0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_GOOD);
	u32 frames = out.frames;
	Wait(&cd, 5);
	CHECK_EQ(out.frames, frames);
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[0], 1);
	CHECK_EQ(Command(&cd, SUBCH, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[1], 0x12);
	CHECK_EQ(Command(&cd, {0x4b, 0, 0, 0, 0, 0, 0, 0, 1, 0}, &in), SCSI_STATUS_GOOD);

	puts("audio: end");
	Wait(&cd, 100);
	CHECK_EQ(out.last, 95);			// 最後は LBA 94 
	CHECK_EQ(Command(&cd, SUBCH, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[1], 0x13);
	CHECK_EQ(in[11], 94);
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[0], 3);

	puts("audio: stop unit");
	CHECK_EQ(Command(&cd, {0x48, 0, 0, 0, 1, 1, 0, 2, 1, 0}, &in), SCSI_STATUS_GOOD);
	Wait(&cd, 3);
	CHECK_EQ(Command(&cd, {0x1b, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_GOOD);
	frames = out.frames;
	Wait(&cd, 3);
	CHECK_EQ(out.frames, frames);
	CHECK_EQ(Command(&cd, SUBCH, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[1], 0x15);
	CHECK_EQ(Command(&cd, {0x1b, 0, 0, 0, 2, 0}, &in), SCSI_STATUS_CHECK_CONDITION);

	puts("audio: search");			// D8h の PAUSE は 02h 
	CHECK_EQ(Command(&cd, {0xd8, 0, 1, 0, 0, 0, 0, 0, 0, 0x80}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[0], 2);
	CHECK_EQ(Command(&cd, {0xd9, 1, 2, 0, 0, 0, 0, 0, 0, 0x80}, &in), SCSI_STATUS_GOOD);
	Wait(&cd, 160);					// トラック2のギャップ 
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[0], 0);
	CHECK_EQ(in[1], 0x41);
	CHECK_EQ(in[2], 2);
	CHECK_EQ(in[3], 0);
	CHECK(in[6] >= 0x38 && in[6] <= 0x42);		// 残り 

	puts("audio: data track");		// データも、そのまま音になる。D8h はエラー 
	CHECK_EQ(Command(&cd, {0x48, 0, 0, 0, 2, 1, 0, 2, 1, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(Command(&cd, {0x47, 0, 0, 0, 4, 60, 0, 5, 0, 0}, &in), SCSI_STATUS_GOOD);
	Wait(&cd, 3);
	CHECK(out.last >= 211 && out.last <= 214);
	CHECK_EQ(Command(&cd, {0xd8, 0, 2, 0, 0, 0, 0, 0, 0, 0x80}, &in), SCSI_STATUS_CHECK_CONDITION);

	puts("audio: relative");
	CHECK_EQ(Command(&cd, {0x49, 0, 0, 0, 0, 20, 1, 0, 5, 0}, &in), SCSI_STATUS_GOOD);
	Wait(&cd, 20);
	CHECK_EQ(out.last, 25);
	CHECK_EQ(Command(&cd, {0xa9, 0, 0, 0, 0, 10, 0, 0, 0, 5, 2, 0}, &in), SCSI_STATUS_GOOD);
	Wait(&cd, 20);
	CHECK_EQ(out.last, 215);
	CHECK_EQ(Command(&cd, {0x49, 0, 0, 0, 0, 99, 2, 0, 5, 0}, &in), SCSI_STATUS_CHECK_CONDITION);
	CHECK_EQ(Command(&cd, {0x49, 0, 0, 0, 0, 0, 3, 0, 5, 0}, &in), SCSI_STATUS_CHECK_CONDITION);

	puts("audio: read stops play");
	CHECK_EQ(Command(&cd, {0x48, 0, 0, 0, 1, 1, 0, 2, 1, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(Command(&cd, {0x28, 0, 0, 0, 0, 210, 0, 0, 1, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(Command(&cd, SUBQ, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[0], 3);

	puts("sub-channel formats");
	CHECK_EQ(Command(&cd, {0x42, 0, 0x40, 0, 0, 0, 0, 0, 48, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in.size(), 48);
	CHECK(memcmp(&in[33], "FX-98IF", 8) == 0);
	CHECK_EQ(Command(&cd, {0x42, 0, 0x40, 2, 0, 0, 0, 0, 48, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in.size(), 24);
	CHECK_EQ(in[8], 0);
	CHECK_EQ(Command(&cd, {0x42, 0, 0x40, 3, 0, 0, 2, 0, 48, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[6], 2);
	CHECK(memcmp(&in[9], "FX-98IF", 8) == 0);
	CHECK_EQ(Command(&cd, {0x42, 0, 0x40, 4, 0, 0, 0, 0, 48, 0}, &in), SCSI_STATUS_CHECK_CONDITION);
}

//--------------------------------------------------------------------------------------------------
// Measure
// Desc		: コマンドを1つ送って、終わるまでの時間を測る 
// Param	: ドライブ 
//			: コマンド 
// Return	: 時間（H）
//--------------------------------------------------------------------------------------------------
static u32 Measure(scsi::Cdrom *cd, std::vector<u8> cdb)
{
	std::vector<u8> in;
	gLines = 0;
	CHECK_EQ(Command(cd, cdb, &in), SCSI_STATUS_GOOD);
	return (gLines);
}
//--------------------------------------------------------------------------------------------------
// testSpeed
// Desc		: 読む速さと、頭の移動 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void testSpeed()
{
	puts("speed");
	LongDisc disc;
	scsi::Cdrom cd(SCSI_CDROM_ID, &disc);
	std::vector<u8> in;
	Command(&cd, {0, 0, 0, 0, 0, 0}, &in);

	// 決めなければ、待たない 
	CHECK_EQ(Measure(&cd, {0x28, 0, 0, 0, 0, 200, 0, 0, 20, 0}), 0);
	CHECK_EQ(Measure(&cd, {0x28, 0, 0, 0, 0, 250, 0, 0, 20, 0}), 0);

	// 2倍速。1セクターは 104.895H、100ms は 1573.4H 
	cd.setSpeed(2, 100, 600);
	u32 h = Measure(&cd, {0x28, 0, 0, 0, 0, 200, 0, 0, 20, 0});
	CHECK((h >= 1573 + 2097) && (h <= 1573 + 2097 + 25));
	h = Measure(&cd, {0x28, 0, 0, 0, 0, 220, 0, 0, 20, 0});			// 続き。頭は動かない 
	CHECK((h >= 2097 - 25) && (h <= 2097 + 25));
	h = Measure(&cd, {0x28, 0, 0, 0, 0, 220, 0, 0, 1, 0});			// 戻る 
	CHECK((h >= 1573 + 104) && (h <= 1573 + 110));

	// 間をあけると、先読みした 128 セクター（256KB）は、すぐに来る 
	for (s32 i = 0; i < 20000; i++) {
		cd.process();
	}
	h = Measure(&cd, {0x28, 0, 0, 0, 0, 221, 0, 0, 128, 0});
	CHECK_EQ(h, 0);
	h = Measure(&cd, {0x28, 0, 0, 0, 1, 93, 0, 0, 10, 0});
	CHECK((h >= 1048 - 110) && (h <= 1048 + 25));

	// 先に頭を動かしておく。すぐに GOOD が返って、動いている間に、ほかのことができる 
	CHECK_EQ(Measure(&cd, {0x2b, 0, 0, 0, 0, 205, 0, 0, 0, 0}), 0);
	for (s32 i = 0; i < 1000; i++) {
		cd.process();
	}
	h = Measure(&cd, {0x28, 0, 0, 0, 0, 205, 0, 0, 1, 0});
	CHECK((h >= 573 + 104) && (h <= 573 + 110));
}

int main()
{
	testAudio();
	testSpeed();

	Disc disc;
	scsi::Cdrom cd(SCSI_CDROM_ID, &disc);
	std::vector<u8> in;

	puts("unit attention");
	CHECK_EQ(Command(&cd, {0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_CHECK_CONDITION);
	CHECK_EQ(Command(&cd, {0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_GOOD);

	puts("read");
	CHECK_EQ(Command(&cd, {0x28, 0, 0, 0, 0, 210, 0, 0, 2, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in.size(), 4096);
	CHECK_EQ(in[0], 210);
	CHECK_EQ(in[2048], 211);

	puts("sense");		// 何度読んでも消えない。次の命令で消える 
	CHECK_EQ(Command(&cd, {0x28, 0, 0, 0, 0, 10, 0, 0, 1, 0}, &in), SCSI_STATUS_CHECK_CONDITION);
	for (s32 i = 0; i < 2; i++) {
		CHECK_EQ(Command(&cd, {0x03, 0, 0, 0, 18, 0}, &in), SCSI_STATUS_GOOD);
		CHECK_EQ(in.size(), 18);
		CHECK_EQ(in[2], 0x03);
		CHECK_EQ(in[12], 0x1d);
	}
	CHECK_EQ(Command(&cd, {0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(Command(&cd, {0x03, 0, 0, 0, 18, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[2], 0);

	puts("read toc");
	CHECK_EQ(Command(&cd, {0x43, 0, 0, 0, 0, 0, 2, 0, 12, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[5], 0x14);
	CHECK_EQ(in[6], 2);
	CHECK_EQ(in[11], 200);

	// 最後より大きい番号は、リードアウト 
	CHECK_EQ(Command(&cd, {0x43, 0, 0, 0, 0, 0, 3, 0, 12, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[6], 0xaa);
	CHECK_EQ((in[10] << 8) | in[11], 300);

	puts("nec read toc");
	CHECK_EQ(Command(&cd, {0xde, 1, 0, 0, 0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[1], 0x06);		// 300 + 150 = 00'06"00。+1 はしない 
	CHECK_EQ(in[2], 0x00);
	CHECK_EQ(Command(&cd, {0xde, 2, 9, 0, 0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_CHECK_CONDITION);
	CHECK_EQ(Command(&cd, {0x03, 0, 0, 0, 18, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(in[12], 0x22);

	puts("stop, eject");
	CHECK_EQ(Command(&cd, {0x1b, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_GOOD);
	CHECK_EQ(Command(&cd, {0xdc, 0, 0, 0, 0, 0, 0, 0, 0, 0}, &in), SCSI_STATUS_CHECK_CONDITION);
	CHECK_EQ(Command(&cd, {0x1e, 0, 0, 0, 1, 0}, &in), SCSI_STATUS_CHECK_CONDITION);

	printf("test_scsi_cdrom: %d checks, %d failed\n", gCount, gFail);
	return (gFail ? 1 : 0);
}
