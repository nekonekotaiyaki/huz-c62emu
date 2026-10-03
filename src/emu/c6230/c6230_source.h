//--------------------------------------------------------------------------------------------------
// File		: c6230_source.h
// Desc		: SOUNDBOX 音源共通インターフェース（Adpcm/Psg/LineIn等） 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_SOURCE_H__
#define	__C62EMU_C6230_SOURCE_H__

#include "common/types.h"

namespace c62emu {
namespace c6230 {

class Source {
public:
	Source() { }
	virtual ~Source() { }

	virtual const s32 *frames() = 0;
	virtual u32 frameCount() = 0;
	virtual void clearFrames() = 0;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_SOURCE_H__

