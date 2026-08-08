//--------------------------------------------------------------------------------------------------
// File		: iwindow.h
// Desc		: ウィンドウ用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IWINDOW_H__
#define	__C62EMU_IWINDOW_H__

#include "common/types.h"

namespace c62emu {

class IWindow {
public:
	IWindow() {}
	virtual ~IWindow() {}

	virtual s32 init(s32 w, s32 h, const char *title) = 0;
	virtual void shutdown() = 0;

	// 1フレーム分のOSイベントの処理 
	virtual void pumpEvents() = 0;

	// 閉じるボタン等で偽  
	virtual bool isRunning() = 0;

	// D3D12がスワップチェーン作成時に必要とするネイティブハンドル 
	virtual void *nativeHandle() = 0;
};

}	// c62emu

#endif	// __C62EMU_IWINDOW_H__
