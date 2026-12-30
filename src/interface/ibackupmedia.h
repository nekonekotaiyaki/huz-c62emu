//--------------------------------------------------------------------------------------------------
// File		: ibackupmedia.h
// Desc		: バックアップメモリの中身（内蔵、カード）の口。中の形（ファイルシステム）は知らない 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IBACKUPMEDIA_H__
#define	__C62EMU_IBACKUPMEDIA_H__

#include "common/types.h"

namespace c62emu {

class IBackupMedia {
public:
	IBackupMedia() { }
	virtual ~IBackupMedia() { }

	virtual u32 size() const = 0;

	// 範囲（pos + size が、size() 以下）は、呼ぶ側で守る 
	virtual void read(u32 pos, u8 *data, u32 size) = 0;
	virtual bool write(u32 pos, const u8 *data, u32 size) = 0;	// 保存できなければ false 
};

}	// c62emu

#endif	// __C62EMU_IBACKUPMEDIA_H__
