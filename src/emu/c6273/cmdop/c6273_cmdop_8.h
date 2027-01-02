//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_8.h
// Desc		: AURORA コマンド Write TE register
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_8_H__
#define	__C62EMU_C6273_CMDOP_8_H__

#include "common/types.h"
#include "c6273_icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp8 : public CmdOp {
public:
	CmdOp8(ICmdDispatcher *te);
	virtual ~CmdOp8();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mTE;
	u16	mWordBuffer[256];	// 使うのは先頭だけ。長さのおかしいコマンドが来ても、mWordCounter（8bit）の分まで受けられるようにする 
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_8_H__

