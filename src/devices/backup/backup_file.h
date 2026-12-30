//--------------------------------------------------------------------------------------------------
// File		: backup_file.h
// Desc		: バックアップメモリの中身を、ホストのファイルに置く 
//			: ファイルの形は、当時のデバッガ（FXDB）の PCFXBACK.RAM、PCFXCARD.RAM と同じ。そのまま行き来できる 
//
// 出典: 大きさごとの値は FILELIB.TXT。先頭の印と、FAT の先頭は、FXDB が作ったファイルで確かめた 
// 【CAUTION】 
//   - 64KB は、FXDB にはあるが、FILELIB.TXT にはない 
//   - 開いている間に、ほかのアプリがファイルを書き換えても、気づかない（中身は、開いたときに全部読む） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_BACKUP_FILE_H__
#define	__C62EMU_BACKUP_FILE_H__

#include "common/types.h"
#include "interface/ibackupmedia.h"
#include <stdio.h>
#include <vector>

namespace c62emu {

class BackupFile : public IBackupMedia {
public:
	enum Kind {
		KIND_SRAM,		// 内蔵 
		KIND_CARD,		// カード 
	};

	BackupFile();
	virtual ~BackupFile();

	// 開く。なければ、初期化済みのものを作る。sizeKb は、作るときの大きさ（32〜8192） 
	bool open(const char *path, Kind kind, u32 sizeKb);
	void close();

	// IBackupMedia 
	virtual u32 size() const override;
	virtual void read(u32 pos, u8 *data, u32 size) override;
	virtual bool write(u32 pos, const u8 *data, u32 size) override;

private:
	bool Load(const char *path);
	bool Create(const char *path, Kind kind, u32 sizeKb);

	FILE			*mFile;
	std::vector<u8>	mData;
};

}	// c62emu

#endif	// __C62EMU_BACKUP_FILE_H__
