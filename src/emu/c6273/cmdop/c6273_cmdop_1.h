//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_1.h
// Desc		: AURORA コマンド Triangle strip
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_1_H__
#define	__C62EMU_C6273_CMDOP_1_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOp1 : public CmdOp {
public:
	CmdOp1(ICmdDispatcher *te);
	virtual ~CmdOp1();

	// ICmdOp
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mTE;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_1_H__

