//--------------------------------------------------------------------------------------------------
// File		: ivdcselector.h
// Desc		: VdcSelectorインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IVDC_SELECTOR_H__
#define	__C62EMU_IVDC_SELECTOR_H__

#include "common/types.h"
#include "ivideodevice.h"

namespace c62emu {

class IVdcSelector {
public:
	IVdcSelector() { }
	virtual ~IVdcSelector() { }
	virtual s32 dispatch(bool auroraSelected, bool use7MHz) = 0;
};

}	// c62emu

#endif	// __C62EMU_IVDC_SELECTOR_H__

