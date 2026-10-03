//--------------------------------------------------------------------------------------------------
// File		: sb_direct_input.h
// Desc		: SOUNDBOX 441.1kHz→44.1kHz 直接入力 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SB_DIRECT_INPUT_H__
#define	__C62EMU_SB_DIRECT_INPUT_H__

#include "common/types.h"
#include "sb_input.h"
#include <atomic>

namespace c62emu {

class SbDirectInput : public SbInput {
public:
	SbDirectInput();
	virtual ~SbDirectInput();

	// 出力側へ44.1kHzで取り出す 
	virtual void pull(s16 *stream, s32 numFrames) override;	
};

}	// c62emu

#endif	// __C62EMU_SB_DIRECT_INPUT_H__
		
