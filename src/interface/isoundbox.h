//--------------------------------------------------------------------------------------------------
// File		: isoundbox.h
// Desc		: SOUNDBOX インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ISOUNDBOX_H__
#define	__C62EMU_ISOUNDBOX_H__

#include "common/types.h"

// 入口 
#define	C62EMU_SB_INPUT_ADPCM	(0)
#define	C62EMU_SB_INPUT_LINE	(1)
#define	C62EMU_SB_INPUT_PSG		(2)

namespace c62emu {

class ISoundBox {
public:
	ISoundBox() { }
	virtual ~ISoundBox() { }
	
	virtual void setWeight(u32 input, s32 weight) = 0;
	virtual void write(u32 input, const s16 *stream, s32 numSamples) = 0;
	virtual void read(s16 *stream, s32 numSamples) = 0;
};

}	// c62emu

#endif	// __C62EMU_ISOUNDBOX_H__


