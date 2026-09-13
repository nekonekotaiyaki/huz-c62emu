//--------------------------------------------------------------------------------------------------
// File		: iaudio.h
// Desc		: オーディオ用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IAUDIO_H__
#define	__C62EMU_IAUDIO_H__

#include "common/types.h"
#include "isoundbox.h"

namespace c62emu {

class IAudio {
public:
	IAudio() { }
	virtual ~IAudio() { }

	virtual s32 init(s32 sampleRate, u32 channels) = 0;
	virtual void shutdown() = 0;

	// 中断/再開  
	virtual void suspend() = 0;
	virtual void resume() = 0;

	// コアを設定 
	virtual void attachSource(ISoundBox *mixer) = 0;
};

}	// c62emu

#endif	// __C62EMU_IAUDIO_H__

