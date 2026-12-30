//--------------------------------------------------------------------------------------------------
// File		: backup_file.cpp
// Desc		: バックアップメモリの中身を、ホストのファイルに置く 
//--------------------------------------------------------------------------------------------------
#include "backup_file.h"
#include "common/file.h"
#include "common/logger.h"
#include <errno.h>
#include <string.h>

#define	BACKUP_SECTOR		(128)
#define	BACKUP_SIZE_MIN		(32 * 1024)
#define	BACKUP_SIZE_MAX		(8 * 1024 * 1024)
#define	BACKUP_MEDIA_ID		(0xF9)

// 先頭のセクターの中の位置（数値は、下位が先） 
#define	BOOT_ID				(3)
#define	BOOT_SECTOR_SIZE	(11)
#define	BOOT_CLUSTER		(13)
#define	BOOT_RESERVED		(14)
#define	BOOT_FAT_COUNT		(16)
#define	BOOT_DIR_ENTRIES	(17)
#define	BOOT_SECTORS		(19)
#define	BOOT_MEDIA			(21)
#define	BOOT_FAT_LENGTH		(22)
#define	BOOT_TRACK_SECTORS	(24)
#define	BOOT_HEADS			(26)
#define	BOOT_SECTORS_LONG	(32)

namespace c62emu {

// 大きさごとの形 
struct BACKUPSHAPE {
	u32	sizeKb;
	u32	dirEntries;
	u32	cluster;		// 1クラスターのセクター数 
	u32	fatLength;		// FAT のセクター数 
	bool	isFat16;
};
static const BACKUPSHAPE sShape[] = {
	{   32,  64, 1,   3, false },
	{   64, 136, 1,   6, false },
	{  128, 252, 1,  12, false },
	{  256, 256, 1,  23, false },
	{  512, 256, 1,  47, false },
	{ 1024, 260, 1, 126, true },
	{ 2048, 256, 2, 127, true },
	{ 4096, 252, 4, 128, true },
	{ 8192, 252, 8, 128, true },
};

//--------------------------------------------------------------------------------------------------
// Put16
// Desc		: 2バイトの値を置く（下位が先） 
// Param	: 先頭 
//			: 値 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void Put16(u8 *p, u32 value)
{
	p[0] = (u8)value;
	p[1] = (u8)(value >> 8);
}

//--------------------------------------------------------------------------------------------------
// BackupFile
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BackupFile::BackupFile()
{
	mFile = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~BackupFile
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
BackupFile::~BackupFile()
{
	close();
}
//--------------------------------------------------------------------------------------------------
// open
// Desc		: ファイルを開いて、中身を読む。なければ、初期化済みのものを作る。あるものの中身は、変えない 
// Param	: パス 
//			: 種類 
//			: 作るときの大きさ（KB） 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool BackupFile::open(const char *path, Kind kind, u32 sizeKb)
{
	close();
	errno = 0;
	mFile = fileOpen(path, "r+b");

	// ないときだけ作る。ほかの理由で開けないものを、上書きしないため 
	bool ok = false;
	if (mFile != nullptr) {
		ok = Load(path);
	}
	else if (errno == ENOENT) {
		ok = Create(path, kind, sizeKb);
	}
	else {
		C62EMU_LOG_WARN("backup", "cannot open: %s", path);
	}
	if (!ok) {
		close();
	}
	return (ok);
}
//--------------------------------------------------------------------------------------------------
// close
// Desc		: ファイルを閉じる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void BackupFile::close()
{
	if (mFile != nullptr) {
		fclose(mFile);
		mFile = nullptr;
	}
	mData.clear();
}
//--------------------------------------------------------------------------------------------------
// size
// Desc		: 大きさ 
// Param	: なし 
// Return	: バイト数 
//--------------------------------------------------------------------------------------------------
u32 BackupFile::size() const
{
	return ((u32)mData.size());
}
//--------------------------------------------------------------------------------------------------
// read
// Desc		: 読む 
// Param	: 位置 
//			: 格納先 
//			: バイト数 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void BackupFile::read(u32 pos, u8 *data, u32 size)
{
	if (size != 0) {
		memcpy(data, mData.data() + pos, size);
	}
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: 書く。すぐに、ファイルにも書く 
// Param	: 位置 
//			: データ 
//			: バイト数 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool BackupFile::write(u32 pos, const u8 *data, u32 size)
{
	if (size == 0) {
		return (true);
	}
	if ((fseek(mFile, (long)pos, SEEK_SET) != 0) || (fwrite(data, 1, size, mFile) != size) || (fflush(mFile) != 0)) {
		clearerr(mFile);
		return (false);
	}
	memcpy(mData.data() + pos, data, size);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Load
// Desc		: 開いたファイルの中身を、全部読む 
// Param	: パス（メッセージ用） 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool BackupFile::Load(const char *path)
{
	long size = (fseek(mFile, 0, SEEK_END) == 0) ? ftell(mFile) : -1;
	if ((size < BACKUP_SIZE_MIN) || (size > BACKUP_SIZE_MAX) || ((size % BACKUP_SECTOR) != 0)) {
		C62EMU_LOG_WARN("backup", "not a backup memory file (size %ld): %s", size, path);
		return (false);
	}
	mData.resize((size_t)size);
	if ((fseek(mFile, 0, SEEK_SET) != 0) || (fread(mData.data(), 1, mData.size(), mFile) != mData.size())) {
		C62EMU_LOG_WARN("backup", "cannot read: %s", path);
		return (false);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// Create
// Desc		: 初期化済みのファイルを作る 
// Param	: パス 
//			: 種類 
//			: 大きさ（KB） 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool BackupFile::Create(const char *path, Kind kind, u32 sizeKb)
{
	const BACKUPSHAPE *shape = nullptr;
	for (u32 i = 0; i < sizeof(sShape) / sizeof(sShape[0]); i++) {
		if (sShape[i].sizeKb == sizeKb) {
			shape = &sShape[i];
		}
	}
	if (shape == nullptr) {
		C62EMU_LOG_WARN("backup", "size must be 32, 64, 128, 256, 512, 1024, 2048, 4096 or 8192 (KB): %u", sizeKb);
		return (false);
	}

	mData.assign((size_t)sizeKb * 1024, 0);
	u8 *boot = mData.data();
	static const u8 mark[BOOT_ID] = { 0x24, 0x8A, 0xDF };
	memcpy(boot, mark, sizeof(mark));
	memcpy(boot + BOOT_ID, (kind == KIND_SRAM) ? "PCFXSram" : "PCFXCard", 8);
	Put16(boot + BOOT_SECTOR_SIZE, BACKUP_SECTOR);
	boot[BOOT_CLUSTER] = (u8)shape->cluster;
	Put16(boot + BOOT_RESERVED, 1);
	boot[BOOT_FAT_COUNT] = 1;
	Put16(boot + BOOT_DIR_ENTRIES, shape->dirEntries);
	u32 sectors = (u32)mData.size() / BACKUP_SECTOR;
	if (sectors < 0x10000) {
		Put16(boot + BOOT_SECTORS, sectors);
	}
	else {
		Put16(boot + BOOT_SECTORS_LONG, sectors);
		Put16(boot + BOOT_SECTORS_LONG + 2, sectors >> 16);
	}
	boot[BOOT_MEDIA] = BACKUP_MEDIA_ID;
	Put16(boot + BOOT_FAT_LENGTH, shape->fatLength);
	Put16(boot + BOOT_TRACK_SECTORS, 1);
	Put16(boot + BOOT_HEADS, 1);

	// FAT の先頭の2項目 
	u8 *fat = boot + BACKUP_SECTOR;
	memset(fat, 0xFF, shape->isFat16 ? 4 : 3);
	fat[0] = BACKUP_MEDIA_ID;

	mFile = fileOpen(path, "w+b");
	if ((mFile == nullptr) || (fwrite(mData.data(), 1, mData.size(), mFile) != mData.size()) || (fflush(mFile) != 0)) {
		C62EMU_LOG_WARN("backup", "cannot create: %s", path);
		return (false);
	}
	C62EMU_LOG_INFO("backup", "created: %s (%u KB)", path, sizeKb);
	return (true);
}

}	// c62emu
