//--------------------------------------------------------------------------------------------------
// File		: iplatform.h
// Desc		: プラットフォーム用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IPLATFORM_H__
#define	__C62EMU_IPLATFORM_H__

#include "common/types.h"
#include "iwindow.h"
#include "iinput.h"
#include "iaudio.h"

namespace c62emu {

class IPlatform {
public:
	IPlatform() {
		mWindow = nullptr;
		mInput = nullptr;
		mAudio = nullptr;
	}
	virtual ~IPlatform() { }

	virtual void pumpEvents() = 0;
	virtual bool isRunning() = 0;

	// set interfaces
	inline void setWindow(IWindow *window) {
		mWindow = window;
	}
	inline void setInput(IInput *input) {
		mInput = input;
	}
	inline void setAudio(IAudio *audio) {
		mAudio = audio;
	}

	// get interfaces
	inline IWindow *window() {
		return (mWindow);
	}
	inline IInput *input() {
		return (mInput);
	}
	inline IAudio *audio() {
		return (mAudio);
	}

protected:	
	IWindow	*mWindow;
	IInput	*mInput;
	IAudio	*mAudio;
};

}	// c62emu

#endif	// __C62EMU_IPLATFORM_H__

