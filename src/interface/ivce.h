//--------------------------------------------------------------------------------------------------
// File		: ivce.h
// Desc		: VCEインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IVCE_H__
#define	__C62EMU_IVCE_H__

#include "common/types.h"
#include "ivdcselector.h"
#include "ikingrasterizer.h"
#include "irainrasterizer.h"

namespace c62emu {

class IVce {
public:
	IVce() { }
	virtual ~IVce() { }
	virtual void output() = 0;
	virtual void latchRaster(s32 raster, u16 *vceRegs, u16 *plttRAM) = 0;
	virtual void latchScreen(u16 CR, u16 oe) = 0;
	virtual void attachVideoDevice(
		IVdcSelector *vdc,
		IKingRasterizer *king,
		IRainRasterizer *rainbow) = 0;
};


}	// c62emu

#endif	// __C62EMU_IVCE_H__
		
