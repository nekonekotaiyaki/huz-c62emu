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
	virtual s32 setHeader(u16 word) override;
	virtual s32 exec(u16 word) override;

private:
	s32 Decode(u16 word);
	s32 DecodeVertex(u8 option, u16 word);
	u32 VertexWords(u8 option) const;

	ICmdDispatcher	*mTE;
	u16	mWordBuffer[256];
	u32	mGroupCounter;
	u32	mVertexIndex;
};

}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_CMDOP_1_H__

