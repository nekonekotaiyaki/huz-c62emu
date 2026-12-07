//--------------------------------------------------------------------------------------------------
// File		: c6273_icmdop.h
// Desc		: コマンド実体 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_ICMDOP_H__
#define	__C62EMU_C6273_ICMDOP_H__

#include "common/types.h"

// ステート 
#define	C6273_CMD_OP_STAT_ERROR		(-1)
#define	C6273_CMD_OP_STAT_COMPLETE		(0)
#define	C6273_CMD_OP_STAT_CONTINUE		(1)

namespace c62emu {
namespace c6273 {

class ICmdOp {
public:
	ICmdOp() { }
	virtual ~ICmdOp() { }
	virtual s32 setHeader(u16 word) = 0;
	virtual s32 exec(u16 word) = 0;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_ICMDOP_H__

