//--------------------------------------------------------------------------------------------------
// File		: irasterizer.h
// Desc		: ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IRASTERIZER_H__
#define	__C62EMU_IRASTERIZER_H__

#include "common/types.h"

namespace c62emu {

class IRasterizer {
public:
	struct VERTEX {
		s32	x, y, z;
		s32	rw;
		s16	u, v;
		u16	I;
		u16 C;
	};

	IRasterizer() { }
	virtual ~IRasterizer() { }
	virtual s32 dispatch() = 0;
	virtual u32 drawTriangle(const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr) = 0;

};

}	// c62emu

#endif	//__C62EMU_IRASTERIZER_H__

