//--------------------------------------------------------------------------------------------------
// File		: c6230_adp.h
// Desc		: SOUNDBOX ADPCM
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_ADP_H__
#define	__C62EMU_C6230_ADP_H__

#include "common/types.h"

namespace c62emu {
namespace c6230 {

class Adpcm {
public:
	Adpcm();
	virtual ~Adpcm();

private:
	class Channel {
	public:
		Channel();
		virtual ~Channel();
	private:
	} mChannel[2];
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_ADP_H__

