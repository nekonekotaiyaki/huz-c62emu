//--------------------------------------------------------------------------------------------------
// File		: igraphics.h
// Desc		: グラフィック用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IGRAPHICS_H__
#define	__C62EMU_IGRAPHICS_H__

#include "common/types.h"

namespace c62emu {

class IGraphics {
public:
	IGraphics() { }
	virtual ~IGraphics() { }

	virtual s32 init(void *handle, s32 w, s32 h, bool fullscreen) = 0;
	virtual s32 shutdown() = 0;
	virtual s32 drawFrame(double delta) = 0;
	virtual s32 switchVideoOutSource(void *src) = 0;
};

}	// c62emu

#endif	// __C62EMU_IGRAPHICS_H__


