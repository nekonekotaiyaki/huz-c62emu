//--------------------------------------------------------------------------------------------------
// File		: ikbus.h
// Desc		: K-BUS インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IKBUS_H__
#define	__C62EMU_IKBUS_H__

#include "common/types.h"

namespace c62emu {

class IKbus {
public:
	IKbus() { }
	virtual ~IKbus() { }

	// KRAMから取り出し 
	virtual u32 fetch() = 0;

	// バスステータス 
	virtual u32 status() = 0;
};


}	// c62emu

#endif	// __C62EMU_IKBUS_H__
		
