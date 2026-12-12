//--------------------------------------------------------------------------------------------------
// File		: c6230_core.h
// Desc		: SOUNDBOX コア 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6230_CORE_H__
#define	__C62EMU_C6230_CORE_H__

#include "common/types.h"
#include "interface/idevice.h"
#include "interface/isoundbox.h"
#include "c6230_reg.h"
#include "c6230_psg.h"
#include "c6230_adp.h"
#include "c6230_linein.h"

namespace c62emu {
namespace c6230 {

class Core : public IDevice {
public:
	Core(ISoundBox *mixer);
	virtual ~Core();

	// IDevice
	virtual void reset() override;
	virtual void process() override;

	// Kbusのデータを受け取るのはADPCMだけ 
	inline IKbusReceiver *adpcm() {
		return (mAdp);
	}

	// CD-DA の入口（ラインイン）
	inline ICdAudioOut *lineIn() {
		return (mLineIn);
	}

	// クロックを受け取るのはPSGだけ 
	inline IClock *psg() {
		return (mPsg);
	}

	// CPUからのレジスタ書き込み 
	inline void writeReg(u8 no, u8 value) {
		if (no <= C6230_REG_PSG_LFOCR) {
			mPsg->writeReg(no, value);
			return;
		}
		mReg->setReg(no, value);
	}

private:
	void SendToMixer(ISource *src, u32 input);

	ISoundBox	*mMixer;
	Psg			*mPsg;
	Adpcm		*mAdp;
	LineIn		*mLineIn;
	Register	*mReg;
	s16			mOut[1024 * 2];	// L,R,L,R,L,R...
};

}	// c6230
}	// c62emu

#endif	// __C62EMU_C6230_CORE_H__
