//--------------------------------------------------------------------------------------------------
// File		: isoundbox.h
// Desc		: SOUNDBOX インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ISOUNDBOX_H__
#define	__C62EMU_ISOUNDBOX_H__

#include "common/types.h"

namespace c62emu {

class ISoundBox {
public:
	ISoundBox() { }
	virtual ~ISoundBox() { }
	
	virtual void write(const s16 *stream, s32 numSamples) = 0;
	virtual void read(s16 *stream, s32 numSamples) = 0;
};

}	// c62emu

#endif	// __C62EMU_ISOUNDBOX_H__


