//--------------------------------------------------------------------------------------------------
// File		: icmdop.h
// Desc		: コマンド実体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICMD_OP_H__
#define	__C62EMU_ICMD_OP_H__

#include "common/types.h"

// ステート 
#define	C62EMU_CMD_OP_STAT_ERROR		(-1)
#define	C62EMU_CMD_OP_STAT_COMPLETE		(0)
#define	C62EMU_CMD_OP_STAT_CONTINUE		(1)

namespace c62emu {

class ICmdOp {
public:
	ICmdOp() { }
	virtual ~ICmdOp() { }
	virtual s32 setHeader(u16 word) = 0;
	virtual s32 exec(u16 word) = 0;
};

}	// c62emu

#endif	// __C62EMU_ICMD_OP_H__

