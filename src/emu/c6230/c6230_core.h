//--------------------------------------------------------------------------------------------------
// File		: c6230_core.h
// Desc		: SOUNDBOX コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_CORE_H__
#define	__C62EMU_C6230_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/isoundbox.h"
#include "c6230_psg.h"
#include "c6230_adp.h"
#include "c6230_linein.h"

namespace c62emu {
namespace c6230 {

class Core : public IDevice {
public:
	Core(ISoundBox *mixer);
	virtual ~Core();

	virtual void reset() override;
	virtual void process() override;

	inline IKbusReceiver *kbusReceiver() {
		return (mAdp);
	}

private:
	ISoundBox	*mMixer;
	Psg			*mPsg;
	Adpcm		*mAdp;
	LineIn		*mLineIn;
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_CORE_H__
