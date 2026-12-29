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

// トラック1=オーディオ 100、トラック2=データ 200〜299。セクターの先頭に LBA を入れて返す 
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
	bool readAudio(u32, s16 *) override { return (false); }
};

// コマンドを1つ送って、ステータスを返す。受け取ったデータは in に入る 
static u8 Command(scsi::Cdrom *cd, std::vector<u8> cdb, std::vector<u8> *in)
{
	in->clear();
	size_t pos = 0;
	u8 status = 0xff;
	cd->onBusChanged(C62EMU_SCSI_SIG_SEL, 1 << SCSI_CDROM_ID);
	cd->onBusChanged(0, 0);
	for (s32 i = 0; i < 100000; i++) {
		u32 sig = cd->driveSignals();
		if (!(sig & C62EMU_SCSI_SIG_BSY)) {
			break;
		}
		if (!(sig & C62EMU_SCSI_SIG_REQ)) {
			cd->process();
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

int main()
{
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
