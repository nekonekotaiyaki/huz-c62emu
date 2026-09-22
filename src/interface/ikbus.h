//--------------------------------------------------------------------------------------------------
// File		: ikbus.h
// Desc		: K-BUS インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IKBUS_H__
#define	__C62EMU_IKBUS_H__

#include "common/types.h"

#define	KBUS_SIG_ACTIVE		(1 << 0)
#define	KBUS_SIG_KICK		(1 << 1)

namespace c62emu {

class IKbus {
public:
	IKbus() { }
	virtual ~IKbus() { }
	virtual u32 fetch() = 0;
	virtual u32 signal() = 0;
};


}	// c62emu

#endif	// __C62EMU_IKBUS_H__
		
