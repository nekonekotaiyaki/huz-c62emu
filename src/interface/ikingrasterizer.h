//--------------------------------------------------------------------------------------------------
// File		: ikingrasterizer.h
// Desc		: KING用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IKING_RASTERIZER_H__
#define	__C62EMU_IKING_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"

namespace c62emu {

class IKingRasterizer : public IRasterizer {
public:
	IKingRasterizer() { }
	virtual ~IKingRasterizer() { }
};

}	// c62emu

#endif	//__C62EMU_IKING_RASTERIZER_H__

