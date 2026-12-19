//--------------------------------------------------------------------------------------------------
// File		: iinput.h
// Desc		: 入力用インターフェース 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_IINPUT_H__
#define	__C62EMU_IINPUT_H__

#include "common/types.h"

// 入力定義の数。パッドは padXX、マウスは mouseXX（口ごとに6個 × 2口 = 12個）。
// padId、mouseId は、0〜11 の連続した番号（pad00〜pad05 が 0〜5、pad10〜pad15 が 6〜11）
#define	C62EMU_KP_PAD_MAX	(12)
#define	C62EMU_KP_MOUSE_MAX	(12)

// K-PORT のパッドのボタンID。isPadButtonDown() の button に渡す。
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

// K-PORT のマウスのボタンID。isMouseButtonDown() の button に渡す
#define	C62EMU_KP_MOUSE_L	(0)		// SW-L（左ボタン）
#define	C62EMU_KP_MOUSE_R	(1)		// SW-R（右ボタン）

namespace c62emu {

class IInput {
public:
	IInput() { }
	virtual ~IInput() { }

	virtual s32 init() = 0;
	virtual void shutdown() = 0;

	// パッドの定義 padId（0〜C62EMU_INPUT_PAD_MAX-1）の、ボタン button（C62EMU_KP_B1 など）が押されているか。
	// 定義がない padId は、押されていない
	virtual bool isPadButtonDown(s32 padId, s32 button) = 0;

	// マウスの定義 mouseId（0〜C62EMU_INPUT_MOUSE_MAX-1）の、ボタン button（C62EMU_KP_MOUSE_L、R）が押されているか。
	// 定義がない mouseId は、押されていない
	virtual bool isMouseButtonDown(s32 mouseId, s32 button) = 0;

	// マウスの定義 mouseId の移動量。前回この関数を呼んでからの合計を返し、内部では0に戻す。
	// 右が +X、下が +Y。定義がない mouseId は 0
	virtual void getMouseDelta(s32 mouseId, s32 *dx, s32 *dy) = 0;

	virtual void updateJoystickStatus(bool connected) = 0;

};

}	// c62emu

#endif	// __C62EMU_IINPUT_H__

