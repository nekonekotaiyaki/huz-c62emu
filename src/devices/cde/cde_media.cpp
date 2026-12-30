//--------------------------------------------------------------------------------------------------
// File		: cde_media.cpp
// Desc		: .cde ファイル（huz-c62tool の cdmake が作る）を、CD のディスクとして見せる 
//			: 形は、huz-c62tool の cdmake/cdewriter.cpp に書いてある。数値は下位が先 
//--------------------------------------------------------------------------------------------------
#include "cde_media.h"
#include "common/file.h"
#include "common/logger.h"
#include <string.h>

// .cde の形 
#define	CDE_MAGIC			"CD Emulator control file"
#define	CDE_HEADER_SIZE		(0x100)
#define	CDE_RECORD_SIZE		(0x100)
#define	CDE_CHECK_OFFSET	(0xfe)			// チェック値（2バイト）
#define	CDE_PATH_OFFSET		(0x80)
#define	CDE_FILE_MAX		(1024 * 1024)	// 読み込む上限。壊れたファイルのため 
#define	CDE_TRACK_MAX		(99)

// 種別（レコードの +01）
#define	CDE_TYPE_AUDIO			(0)
#define	CDE_TYPE_MODE1			(2)
#define	CDE_TYPE_MODE2_FORM1	(4)

// 区分（レコードの +0C）
#define	CDE_KIND_FILE		(1)

#define	CDE_AUDIO_SIZE		(C62EMU_CD_DA_FRAMES * 4)	// 2352。s16 ステレオ 

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Get16
// Desc		: 下位が先の16ビットを取り出す
// Param	: 位置
// Return	: 値
//--------------------------------------------------------------------------------------------------
static u32 Get16(const u8 *p)
{
	return ((u32)(p[0] | (p[1] << 8)));
}
//--------------------------------------------------------------------------------------------------
// Get32
// Desc		: 下位が先の32ビットを取り出す
// Param	: 位置
// Return	: 値
//--------------------------------------------------------------------------------------------------
static u32 Get32(const u8 *p)
{
	return (Get16(p) | (Get16(p + 2) << 16));
}
//--------------------------------------------------------------------------------------------------
// BaseFolder
// Desc		: パスの、フォルダーの部分を取り出す
// Param	: パス
// Return	: フォルダー。最後に区切りが付く。フォルダーがなければ空
//--------------------------------------------------------------------------------------------------
static std::string BaseFolder(const std::string &path)
{
	size_t pos = path.find_last_of("/\\");
	return ((pos == std::string::npos) ? std::string() : path.substr(0, pos + 1));
}
//--------------------------------------------------------------------------------------------------
// IsAbsolute
// Desc		: 絶対パスか
// Param	: パス（区切りは '/'）
// Return	: 絶対パスなら true
//--------------------------------------------------------------------------------------------------
static bool IsAbsolute(const std::string &path)
{
	return ((!path.empty() && (path[0] == '/')) || ((path.size() > 1) && (path[1] == ':')));
}

//--------------------------------------------------------------------------------------------------
// CdeMedia
// Desc		: コンストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
CdeMedia::CdeMedia()
{
	mSectors = 0;
	mFile = nullptr;
	mFileArea = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~CdeMedia
// Desc		: デストラクタ
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
CdeMedia::~CdeMedia()
{
	Unload();
}
//--------------------------------------------------------------------------------------------------
// load
// Desc		: .cde を読む。前に読んだものは捨てる 
//			: 書かれたファイルは、あるかと、大きさだけを調べる（中身は、読むときに開く）
// Param	: .cde のパス
// Return	: true=成功
//--------------------------------------------------------------------------------------------------
bool CdeMedia::load(const char *path)
{
	Unload();

	std::vector<u8> image;
	if (!ReadImage(path, &image)) {
		return (false);
	}
	if (!ParseAreas(image, BaseFolder(path)) || !MakeTracks()) {
		C62EMU_LOG_WARN("cde", "broken CDE file: %s", path);
		Unload();
		return (false);
	}
	CheckFiles();
	return (true);
}
//--------------------------------------------------------------------------------------------------
// isLoaded
// Desc		: ディスクが入っているか
// Param	: なし
// Return	: true=入っている
//--------------------------------------------------------------------------------------------------
bool CdeMedia::isLoaded()
{
	return (mSectors > 0);
}
//--------------------------------------------------------------------------------------------------
// sectorCount
// Desc		: 全セクター数（リードアウトの位置）
// Param	: なし
// Return	: セクター数
//--------------------------------------------------------------------------------------------------
u32 CdeMedia::sectorCount()
{
	return (mSectors);
}
//--------------------------------------------------------------------------------------------------
// trackCount
// Desc		: トラックの数
// Param	: なし
// Return	: トラックの数
//--------------------------------------------------------------------------------------------------
u32 CdeMedia::trackCount()
{
	return ((u32)mTrack.size());
}
//--------------------------------------------------------------------------------------------------
// trackInfo
// Desc		: トラックの情報。先頭は、インデックス1以上の最初の位置（ギャップは含まない）
// Param	: トラック（0始まり）
//			: 出力先
// Return	: true=成功、false=トラックがない
//--------------------------------------------------------------------------------------------------
bool CdeMedia::trackInfo(u32 track, TRACK *info)
{
	if (track >= mTrack.size()) {
		return (false);
	}
	*info = mTrack[track];
	return (true);
}
//--------------------------------------------------------------------------------------------------
// readSector
// Desc		: データのセクターを読む
// Param	: LBA
//			: 出力先（2048バイト）
// Return	: true=成功、false=データではない、読めない
//--------------------------------------------------------------------------------------------------
bool CdeMedia::readSector(u32 lba, u8 *buf)
{
	// CAUTION	: 当時の CD エミュレータが対応していたのは MODE1 だけ。MODE2 FORM1 は、
	//			: ユーザーデータの大きさが同じなので読ませる。MODE0、MODE2、FORM2 は読めない 
	
	AREA *area = FindArea(lba);
	if (!area || ((area->type != CDE_TYPE_MODE1) && (area->type != CDE_TYPE_MODE2_FORM1))) {
		return (false);
	}
	return (ReadArea(area, lba, C62EMU_CD_USER_SIZE, buf));
}
//--------------------------------------------------------------------------------------------------
// readAudio
// Desc		: オーディオのセクターを読む
// Param	: LBA
//			: 出力先（s16 ステレオで C62EMU_CD_DA_FRAMES フレーム）
// Return	: true=成功、false=読めない
//--------------------------------------------------------------------------------------------------
bool CdeMedia::readAudio(u32 lba, s16 *buf)
{
	// CAUTION	: 当時の CD エミュレータは、データのトラックを演奏すると、データをそのまま音にした（NXCD98.TXT 3.3）。
	//			: 2048 バイトのデータを、2352 バイトのセクターにどう詰めたかは、資料にない 
	
	AREA *area = FindArea(lba);
	if (!area) {
		return (false);
	}

	// データのセクターは、ユーザーデータをそのまま音にする。足りない分は無音 
	u8 raw[CDE_AUDIO_SIZE];
	memset(raw, 0, sizeof(raw));
	if (area->type != CDE_TYPE_AUDIO) {
		if (!readSector(lba, raw)) {
			return (false);
		}
	}
	else if (!ReadArea(area, lba, CDE_AUDIO_SIZE, raw)) {
		return (false);
	}
	for (u32 i = 0; i < C62EMU_CD_DA_FRAMES * 2; i++) {
		buf[i] = (s16)Get16(&raw[i * 2]);
	}
	return (true);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// Unload
// Desc		: 読んだものを捨てる
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void CdeMedia::Unload()
{
	if (mFile) {
		fclose(mFile);
		mFile = nullptr;
	}
	mFileArea = nullptr;
	mArea.clear();
	mTrack.clear();
	mSectors = 0;
}
//--------------------------------------------------------------------------------------------------
// ReadImage
// Desc		: .cde ファイルを、そのまま読み込む
// Param	: パス
//			: 出力先
// Return	: true=成功
//--------------------------------------------------------------------------------------------------
bool CdeMedia::ReadImage(const char *path, std::vector<u8> *image)
{
	FILE *fp = fileOpen(path, "rb");
	if (!fp) {
		C62EMU_LOG_WARN("cde", "cannot open CDE file: %s", path);
		return (false);
	}
	u8 buf[4096];
	size_t n;
	while ((image->size() <= CDE_FILE_MAX) && ((n = fread(buf, 1, sizeof(buf), fp)) > 0)) {
		image->insert(image->end(), buf, buf + n);
	}
	fclose(fp);

	size_t magic = strlen(CDE_MAGIC);
	if ((image->size() > CDE_FILE_MAX) || (image->size() < CDE_HEADER_SIZE) ||
		(memcmp(image->data(), CDE_MAGIC, magic) != 0)) {
		C62EMU_LOG_WARN("cde", "not a CDE file: %s", path);
		return (false);
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// ParseAreas
// Desc		: レコードを、区間の一覧にする。レコードは、先頭が FFFFFFFF のものまで
// Param	: .cde の中身
//			: .cde のあるフォルダー
// Return	: true=成功、false=壊れている
//--------------------------------------------------------------------------------------------------
bool CdeMedia::ParseAreas(const std::vector<u8> &image, const std::string &base)
{
	size_t pos = CDE_HEADER_SIZE;
	u32 sum = 0;
	for (size_t i = 0; i < CDE_CHECK_OFFSET; i++) {
		sum += image[i];
	}

	for (;; pos += CDE_RECORD_SIZE) {
		if (pos + 4 > image.size()) {
			return (false);		// 終わりのレコードがない 
		}
		const u8 *p = &image[pos];
		if (Get32(p) == 0xffffffff) {
			break;
		}
		if (pos + CDE_RECORD_SIZE > image.size()) {
			return (false);
		}
		for (u32 i = 0; i < CDE_RECORD_SIZE; i++) {
			sum += p[i];
		}

		AREA a;
		a.type = p[1];
		a.tno = p[2];
		a.index = p[3];
		a.lba = Get32(p + 0x04);
		a.sectors = Get32(p + 0x08);
		a.isFile = (Get16(p + 0x0c) == CDE_KIND_FILE);
		a.fileSize = Get32(p + 0x14);

		// 区間は、すき間なく並んでいる 
		if ((a.lba != mSectors) || (a.sectors > 0xffffffff - mSectors)) {
			return (false);
		}
		mSectors += a.sectors;

		// パス。区切りの '\\' は、どの環境でも開ける '/' に直す 
		// Shift-JIS には、2バイト目が '\\' と同じ文字があるので、先に UTF-8 にする 
		if (a.isFile) {
			for (u32 i = CDE_PATH_OFFSET; (i < CDE_RECORD_SIZE) && (p[i] != 0); i++) {
				a.path += (char)p[i];
			}
			a.path = fileToUtf8(a.path);
			for (size_t i = 0; i < a.path.size(); i++) {
				if (a.path[i] == '\\') {
					a.path[i] = '/';
				}
			}
			if (!IsAbsolute(a.path)) {
				a.path = base + a.path;
			}
		}
		mArea.push_back(a);
	}

	// CAUTION: チェック値が合わないとき、当時の CD エミュレータがどうしたかは確認していない。警告だけにする 
	if ((image[CDE_CHECK_OFFSET] != (u8)(0 - sum)) || (image[CDE_CHECK_OFFSET + 1] != (u8)sum)) {
		C62EMU_LOG_WARN("cde", "check value mismatch.");
	}
	return (true);
}
//--------------------------------------------------------------------------------------------------
// MakeTracks
// Desc		: 区間の一覧から、トラックの一覧を作る。長さは、次のトラックのギャップの手前まで
// Param	: なし
// Return	: true=成功、false=壊れている
//--------------------------------------------------------------------------------------------------
bool CdeMedia::MakeTracks()
{
	for (size_t i = 0; i < mArea.size(); i++) {
		const AREA &a = mArea[i];
		if (a.index == 0) {
			continue;
		}
		if (a.tno == mTrack.size()) {
			mTrack.back().length += a.sectors;		// 今のトラックの続き 
			continue;
		}
		if ((a.tno != mTrack.size() + 1) || (a.tno > CDE_TRACK_MAX)) {
			return (false);
		}
		TRACK t;
		t.startLba = a.lba;
		t.length = a.sectors;
		t.isData = (a.type != CDE_TYPE_AUDIO);
		mTrack.push_back(t);
	}
	return (!mTrack.empty() && (mSectors > 0));
}
//--------------------------------------------------------------------------------------------------
// CheckFiles
// Desc		: 書かれたファイルが、.cde を作ったときのままかを調べる。違えば警告を出す（直さない）
// Param	: なし
// Return	: なし
//--------------------------------------------------------------------------------------------------
void CdeMedia::CheckFiles()
{
	for (size_t i = 0; i < mArea.size(); i++) {
		const AREA &a = mArea[i];
		if (!a.isFile) {
			continue;
		}
		FILE *fp = fileOpen(a.path.c_str(), "rb");
		if (!fp) {
			C62EMU_LOG_WARN("cde", "cannot open file: %s", a.path.c_str());
			continue;
		}
		fseek(fp, 0, SEEK_END);
		u32 size = (u32)ftell(fp);
		fclose(fp);
		if (size != a.fileSize) {
			C62EMU_LOG_WARN("cde", "file size changed (%u -> %u). run cdmake again: %s", a.fileSize, size, a.path.c_str());
		}
		if ((a.type != CDE_TYPE_AUDIO) && (a.type != CDE_TYPE_MODE1) && (a.type != CDE_TYPE_MODE2_FORM1)) {
			C62EMU_LOG_WARN("cde", "unsupported sector mode: %s", a.path.c_str());
		}
	}
}
//--------------------------------------------------------------------------------------------------
// FindArea
// Desc		: LBA を含む区間を探す
// Param	: LBA
// Return	: 区間。なければ nullptr
//--------------------------------------------------------------------------------------------------
CdeMedia::AREA *CdeMedia::FindArea(u32 lba)
{
	for (size_t i = 0; i < mArea.size(); i++) {
		AREA *a = &mArea[i];
		if ((lba >= a->lba) && (lba - a->lba < a->sectors)) {
			return (a);
		}
	}
	return (nullptr);
}
//--------------------------------------------------------------------------------------------------
// ReadArea
// Desc		: 区間から1セクター読む。ギャップと、ファイルの終わりより後ろは0
// Param	: 区間
//			: LBA
//			: 1セクターのバイト数
//			: 出力先
// Return	: true=成功、false=ファイルが開けない
//--------------------------------------------------------------------------------------------------
bool CdeMedia::ReadArea(AREA *area, u32 lba, u32 unit, u8 *buf)
{
	memset(buf, 0, unit);
	if (!area->isFile) {
		return (true);
	}

	// 前と違うファイルなら、開き直す 
	if (mFileArea != area) {
		if (mFile) {
			fclose(mFile);
		}
		mFileArea = nullptr;
		mFile = fileOpen(area->path.c_str(), "rb");
		if (!mFile) {
			C62EMU_LOG_WARN("cde", "cannot open file: %s", area->path.c_str());
			return (false);
		}
		mFileArea = area;
	}

	if (fseek(mFile, (long)((lba - area->lba) * unit), SEEK_SET) == 0) {
		size_t n = fread(buf, 1, unit, mFile);
		(void)n;		// 足りない分は、0のまま 
	}
	return (true);
}

}	// c62emu
