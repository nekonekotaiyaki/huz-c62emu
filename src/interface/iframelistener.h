//--------------------------------------------------------------------------------------------------
// File		: iframelistener.h
// Desc		: フレーム終端の通知を受け取るインターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IFRAME_LISTENER_H__
#define	__C62EMU_IFRAME_LISTENER_H__

#include "common/types.h"

namespace c62emu {

class IFrameListener {
public:
	IFrameListener() { }
	virtual ~IFrameListener() { }

	// 1 フレームぶんのラスターが終わった（emu のフレームの区切り）
	virtual void onFrameEnd() = 0;
};

}	// c62emu

#endif	// __C62EMU_IFRAME_LISTENER_H__

