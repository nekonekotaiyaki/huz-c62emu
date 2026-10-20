//--------------------------------------------------------------------------------------------------
// File		: isuprasterizer.h
// Desc		: 7UP用 ラスタライザーインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ISUP_RASTERIZER_H__
#define	__C62EMU_ISUP_RASTERIZER_H__

#include "common/types.h"
#include "irasterizer.h"

namespace c62emu {

class ISupRasterizer : public IRasterizer {
public:
	ISupRasterizer() { }
	virtual ~ISupRasterizer() { }
};

}	// c62emu

#endif	//__C62EMU_ISUP_RASTERIZER_H__

