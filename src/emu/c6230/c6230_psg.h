//--------------------------------------------------------------------------------------------------
// File		: c6230_psg.h
// Desc		: SOUNDBOX PSG 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_PSG_H__
#define	__C62EMU_C6230_PSG_H__

#include "common/types.h"

namespace c62emu {
namespace c6230 {

class Psg {
public:
	Psg();
	virtual ~Psg();

private:
	class Channel {
	public:
		Channel();
		virtual ~Channel();
	private:
	} mChannel[6];
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_PSG_H__

