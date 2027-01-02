//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_7.h
// Desc		: AURORA コマンド Read pixel
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_7_H__
#define	__C62EMU_C6273_CMDOP_7_H__

#include "common/types.h"
#include "c6273_icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp7 : public CmdOp {
public:
	CmdOp7(ICmdDispatcher *pe);
	virtual ~CmdOp7();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mPE;
	u16	mWordBuffer[256];	// 使うのは先頭だけ。長さのおかしいコマンドが来ても、mWordCounter（8bit）の分まで受けられるようにする 
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_7_H__

