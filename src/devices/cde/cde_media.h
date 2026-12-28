//--------------------------------------------------------------------------------------------------
// File		: cde_media.h
// Desc		: .cde ファイル（huz-c62tool の cdmake が作る）を、CD のディスクとして見せる 
//			: .cde は、どのファイルを、どのセクターに置くかの一覧。中身は、書かれたファイルから読むときに取り出す 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_CDE_MEDIA_H__
#define	__C62EMU_CDE_MEDIA_H__

#include "common/types.h"
#include "interface/icdmedia.h"
#include <stdio.h>
#include <string>
#include <vector>

namespace c62emu {

class CdeMedia : public ICdMedia {
public:
	CdeMedia();
	virtual ~CdeMedia();

	// .cde を読む。読めたら true。書かれたファイルがない、大きさが違う、というときは、警告を出して true 
	bool load(const char *path);

	// ICdMedia
	virtual bool isLoaded() override;
	virtual u32 sectorCount() override;
	virtual u32 trackCount() override;
	virtual bool trackInfo(u32 track, TRACK *info) override;
	virtual bool readSector(u32 lba, u8 *buf) override;
	virtual bool readAudio(u32 lba, s16 *buf) override;

private:
	// .cde の1区間（1レコード）
	struct AREA {
		u8	type;			// 種別（CDE_TYPE_*）
		u8	tno;			// トラック番号（1〜）
		u8	index;			// インデックス番号 
		bool	isFile;		// false なら、ギャップ（中身は0）
		u32	lba;			// 先頭 LBA 
		u32	sectors;		// セクター数 
		u32	fileSize;		// .cde を作ったときの、ファイルの大きさ 
		std::string	path;	// 開くファイル（.cde からの相対パスは、直してある）
	};

	void Unload();
	bool ReadImage(const char *path, std::vector<u8> *image);
	bool ParseAreas(const std::vector<u8> &image, const std::string &base);
	bool MakeTracks();
	void CheckFiles();
	AREA *FindArea(u32 lba);
	bool ReadArea(AREA *area, u32 lba, u32 unit, u8 *buf);

	std::vector<AREA>	mArea;
	std::vector<TRACK>	mTrack;
	u32		mSectors;		// 全セクター数 
	FILE	*mFile;			// 最後に読んだファイル（続けて読むときに、開き直さない）
	AREA	*mFileArea;		// mFile の区間 
};

}	// c62emu

#endif	// __C62EMU_CDE_MEDIA_H__
