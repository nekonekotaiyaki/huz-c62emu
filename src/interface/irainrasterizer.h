//--------------------------------------------------------------------------------------------------
// File		: irainrasterizer.h
// Desc		: RAINBOW用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IRAIN_RASTERIZER_H__
#define	__C62EMU_IRAIN_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"

namespace c62emu {

class IRainRasterizer : public IRasterizer {
public:
	IRainRasterizer() { }
	virtual ~IRainRasterizer() { }
};

}	// c62emu

#endif	//__C62EMU_IRAIN_RASTERIZER_H__

