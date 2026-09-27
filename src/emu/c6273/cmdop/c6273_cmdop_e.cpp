//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_e.cpp
// Desc		: AURORA コマンド Write LUT
//--------------------------------------------------------------------------------------------------
#include "c6273_cmdop_e.h"

namespace c62emu {
namespace c6273 {

CmdOpE::CmdOpE(ICmdDispatcher *o)
{
	// 破棄しちゃダメ 
	mOverlay = o;
}
CmdOpE::~CmdOpE()
{
}
s32 CmdOpE::exec(u16 word)
{
	(void)word;
	return (C62EMU_CMD_OP_STAT_COMPLETE);
}

}	// c6273
}	// c62emu

