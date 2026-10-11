//--------------------------------------------------------------------------------------------------
// File		: ivdcselect.h
// Desc		: VDC SELECTインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VDC_SELECT_H__
#define	__C62EMU_VDC_SELECT_H__

#include "common/types.h"
#include "ivideodevice.h"

namespace c62emu {

class IVdcSelect {
public:
	IVdcSelect() { }
	virtual ~IVdcSelect() { }
	virtual bool selected() = 0;
};

}	// c62emu

#endif	//__C62EMU_IVDC_SELECT_H__

