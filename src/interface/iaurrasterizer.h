//--------------------------------------------------------------------------------------------------
// File		: iaurrasterizer.h
// Desc		: AURORA用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IAUR_RASTERIZER_H__
#define	__C62EMU_IAUR_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"

namespace c62emu {

class IAurRasterizer : public IRasterizer {
public:
	struct VERTEX {
		s32	x, y, z;
		s32	rw;
		s16	u, v;
		u16	I;
		u16 C;
	};

	IAurRasterizer() { }
	virtual ~IAurRasterizer() { }
	virtual u32 drawTriangle(const VERTEX v[3], const s16 *clip, const s16 *st, u16 cr) = 0;
	virtual void swap(
		u16 dpctl,
		u16 peControl,
		u16 icMask,
		u16 clearZ,
		u16 clearColor,
		u16 clearMask,
		u16 frameControl,
		s32 shiftY) = 0;
	virtual void setWriteMask(u16 mask) = 0;
	virtual void latchRaster(s32 line) = 0;
};

}	// c62emu

#endif	//__C62EMU_IAUR_RASTERIZER_H__

