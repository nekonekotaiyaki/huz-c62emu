//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_7.cpp
// Desc		: AURORA コマンド Read pixel
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_7.h"

namespace c62emu {
namespace c6273 {

CmdOp7::CmdOp7(ICmdDispatcher *pe)
{
	// 破棄しちゃダメ 
	mPE = pe;
}
CmdOp7::~CmdOp7()
{
}
s32 CmdOp7::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

