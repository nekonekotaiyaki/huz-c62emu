//--------------------------------------------------------------------------------------------------
// File		: iauroraselect.h
// Desc		: AURORA選択インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IAURORASELECT_H__
#define	__C62EMU_IAURORASELECT_H__

#include "common/types.h"
#include "ivideodevice.h"

namespace c62emu {

class IAuroraSelect {
public:
	IAuroraSelect() { }
	virtual ~IAuroraSelect() { }
	virtual bool selected() = 0;
};

}	// c62emu

#endif	//__C62EMU_IAURORASELECT_H__

