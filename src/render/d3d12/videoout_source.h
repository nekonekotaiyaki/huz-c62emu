//--------------------------------------------------------------------------------------------------
// File		: videoout_source.h
// Desc		: ビデオアウトの基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VIDEOOUT_SOURCE_H__
#define	__C62EMU_VIDEOOUT_SOURCE_H__

#include "common/types.h"
#include "texture2d.h"

namespace c62emu {


class VideoOutSource {
public:
	VideoOutSource() { }
	virtual ~VideoOutSource() { }
	virtual s32 dispatch() = 0;
	virtual Texture2D *texture() = 0;
};

}	// c62emu

#endif	// __C62EMU_VIDEOOUT_SOURCE_H__

