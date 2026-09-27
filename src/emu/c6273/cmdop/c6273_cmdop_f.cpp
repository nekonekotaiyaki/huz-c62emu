//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_f.cpp
// Desc		: AURORA コマンド Read LUT
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_f.h"

namespace c62emu {
namespace c6273 {

CmdOpF::CmdOpF(ICmdDispatcher *o)
{
	// 破棄しちゃダメ 
	mOverlay = o;
}
CmdOpF::~CmdOpF()
{
}
s32 CmdOpF::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

