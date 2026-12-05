//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_f.h
// Desc		: AURORA コマンド Read LUT
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_F_H__
#define	__C62EMU_C6273_CMDOP_F_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOpF : public CmdOp {
public:
	CmdOpF(ICmdDispatcher *o);
	virtual ~CmdOpF();

	// ICmdOp
	virtual s32 setHeader(u16 word) override;
	virtual s32 exec(u16 word) override;

private:
	ICmdDispatcher	*mOverlay;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_F_H__

