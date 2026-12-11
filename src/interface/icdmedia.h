//--------------------------------------------------------------------------------------------------
// File		: icdmedia.h
// Desc		: CD メディア インターフェース（ディスクイメージの供給元）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICDMEDIA_H__
#define	__C62EMU_ICDMEDIA_H__

#include "common/types.h"

#define	C62EMU_CD_USER_SIZE		(2048)	// データトラック(MODE1)のユーザーデータサイズ
#define	C62EMU_CD_DA_FRAMES		(588)	// オーディオ 1 セクターのフレーム数（1/75 秒、44.1kHz）

namespace c62emu {

class ICdMedia {
public:
	// トラック情報
	struct TRACK {
		u32	startLba;	// 先頭 LBA
		u32	length;		// セクター数
		bool isData;	// true=データ、false=オーディオ
	};

	ICdMedia() { }
	virtual ~ICdMedia() { }

	// ディスクが入っているか
	virtual bool isLoaded() = 0;

	// 全セクター数（リードアウト位置）
	virtual u32 sectorCount() = 0;

	// トラック
	virtual u32 trackCount() = 0;
	virtual bool trackInfo(u32 track, TRACK *info) = 0;		// track は 0 始まり

	// データセクターのユーザーデータ(2048バイト)を読む。失敗は false
	virtual bool readSector(u32 lba, u8 *buf) = 0;

	// オーディオセクターを読む。s16 ステレオ(L,R,L,R...)で C62EMU_CD_DA_FRAMES フレーム。失敗は false
	virtual bool readAudio(u32 lba, s16 *buf) = 0;
};

}	// c62emu

#endif	// __C62EMU_ICDMEDIA_H__
