//--------------------------------------------------------------------------------------------------
// File		: irasterizer.h
// Desc		: ラスタライザー基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IRASTERIZER_H__
#define	__C62EMU_IRASTERIZER_H__

#include "common/types.h"

namespace c62emu {

class IRasterizer {
public:
	IRasterizer() { }
	virtual ~IRasterizer() { }
	virtual s32 dispatch() = 0;
};

}	// c62emu

#endif	//__C62EMU_IRASTERIZER_H__

