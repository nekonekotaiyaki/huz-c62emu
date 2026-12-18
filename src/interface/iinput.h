//--------------------------------------------------------------------------------------------------
// File		: iinput.h
// Desc		: 入力用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IINPUT_H__
#define	__C62EMU_IINPUT_H__

#include "common/types.h"

// K-PORT のパッドのボタンID。isButtonDown() の button に渡す。
// 値は、パッドのデータ（FXGABOAD.WRI 2.5）のビット位置と同じ。D13 と D15 は 0 固定（使わない）
#define	C62EMU_KP_B1		(0)		// Ⅰ
#define	C62EMU_KP_B2		(1)		// Ⅱ
#define	C62EMU_KP_B3		(2)		// Ⅲ
#define	C62EMU_KP_B4		(3)		// Ⅳ
#define	C62EMU_KP_B5		(4)		// Ⅴ
#define	C62EMU_KP_B6		(5)		// Ⅵ
#define	C62EMU_KP_SEL		(6)		// Select
#define	C62EMU_KP_RUN		(7)		// Run
#define	C62EMU_KP_U			(8)		// ↑
#define	C62EMU_KP_R			(9)		// →
#define	C62EMU_KP_D			(10)	// ↓
#define	C62EMU_KP_L			(11)	// ←
#define	C62EMU_KP_MODE1		(12)	// MODE1（資料の SW1）
#define	C62EMU_KP_MODE2		(14)	// MODE2（資料の SW2）

// K-PORT のマウスのボタンID。値は、マウスのデータのビット位置と同じ
#define	C62EMU_KP_MOUSE_L	(16)	// SW-L（左ボタン）
#define	C62EMU_KP_MOUSE_R	(17)	// SW-R（右ボタン）

namespace c62emu {

class IInput {
public:
	IInput() { }
	virtual ~IInput() { }

	virtual s32 init() = 0;
	virtual void shutdown() = 0;

	virtual bool isButtonDown(s32 player, s32 button) = 0;

	virtual void updateJoystickStatus(bool connected) = 0;

	// マウスの移動量。前回この関数を呼んでからの合計を返し、内部では0に戻す。
	// 右が +X、下が +Y。マウスがなければ 0 のまま（デフォルト実装）
	virtual void getMouseDelta(s32 player, s32 *dx, s32 *dy) {
		*dx = 0;
		*dy = 0;
	}

};

}	// c62emu

#endif	// __C62EMU_IINPUT_H__

