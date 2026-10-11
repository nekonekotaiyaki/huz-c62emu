//--------------------------------------------------------------------------------------------------
// File		: ivdc.h
// Desc		: VDCインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VDC_H__
#define	__C62EMU_VDC_H__

#include "common/types.h"
#include "ivideodevice.h"

namespace c62emu {

class IVdc : public IVideoDevice {
public:
	IVdc() { }
	virtual ~IVdc() { }
	virtual void output() = 0;
};

}	// c62emu

#endif	//__C62EMU_IVDC_H__

