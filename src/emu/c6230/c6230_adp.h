//--------------------------------------------------------------------------------------------------
// File		: c6230_adp.h
// Desc		: SOUNDBOX ADPCM
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_ADP_H__
#define	__C62EMU_C6230_ADP_H__

#include "common/types.h"
#include "interface/ikbusreceiver.h"

namespace c62emu {
namespace c6230 {

class Adpcm : public IKbusReceiver {
public:
	Adpcm();
	virtual ~Adpcm();

	// IKbusReceiver
	virtual void onTick(IKbus *kbus) override;
	
	// ADPCMカウンター 
	inline u64 cycles() {
		return (mCycles);
	}

private:
	class Channel {
	public:
		Channel();
		virtual ~Channel();
		void decode(u16 input);
	private:
	} *mChannel[2];
	u64	mCycles;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_ADP_H__

