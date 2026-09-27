//--------------------------------------------------------------------------------------------------
// File		: c6273_cmdop_a.h
// Desc		: AURORA コマンド Misc command
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_CMDOP_A_H__
#define	__C62EMU_C6273_CMDOP_A_H__

#include "common/types.h"
#include "interface/icmddispatcher.h"
#include "c6273_cmdop.h"

namespace c62emu {
namespace c6273 {

class CmdOpA : public CmdOp {
public:
	CmdOpA(ICmdDispatcher *te, ICmdDispatcher *pe);
	virtual ~CmdOpA();

	// ICmdOp
	virtual s32 setHeader(u16 word) override;
	virtual s32 exec(u16 word) override;

private:
	s32 Fillbuffer(u16 word);
	s32 Vertextest(u16 word);
	s32 TEsync();
	s32 MatrixOp(u8 kind, u16 word);
	s32 MatrixCopy(u8 kind);

	ICmdDispatcher	*mTE;
	ICmdDispatcher	*mPE;
	u16	mWordBuffer[256];
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_A_H__

