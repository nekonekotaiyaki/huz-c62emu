//--------------------------------------------------------------------------------------------------
// File		: sdl2_input.h
// Desc		: SDL2を使った入力処理 
//			: パッドとマウスの定義は、呼び出し側（huz）が設定から読んで、setPad()、setMouse() で渡す。
//			: SDLInput は、設定ファイルの形を知らない。
//			: 定義の数字は、SDL に依存しない値（SDL の名前の文字列は使わない）
//			:   controller : ボタンの番号 0〜31、ハットの方向 32〜35（上、右、下、左）、
//			:                軸 64〜95（64 + 軸の番号 × 2。＋側は、さらに +1）。接続順に割り当てる
//			:                多くのコントローラでは、左=64、右=65、上=66、下=67 
//			:   keyboard   : USB HID の Usage ID（Keyboard/Keypad ページ。Z=29、↑=82 など）
//			:   mouse      : ボタンの番号 0=左、1=中、2=右、3=X1、4=X2
// CAUTION	: ・マウスのボタンの番号（0〜4）は、この実装での取り決め 
//			: ・SDL2 では、複数のマウスを区別できない。マウスの定義は、すべて同じホストの動きを受け取る 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SDL2_INPUT_H__
#define	__C62EMU_SDL2_INPUT_H__

#include "interface/iinput.h"

struct _SDL_Joystick;

#define	SDLINPUT_PAD_BUTTONS		(15)	// SDLPADDEF の button の数（C62EMU_KP_B1〜MODE2 のID。13 は使わない）
#define	SDLINPUT_CTRL_BUTTON_MAX	(32)	// コントローラのボタンの番号の数（0〜31）
#define	SDLINPUT_CTRL_HAT_UP		(32)	// コントローラのハット 上 
#define	SDLINPUT_CTRL_HAT_RIGHT		(33)	// コントローラのハット 右 
#define	SDLINPUT_CTRL_HAT_DOWN		(34)	// コントローラのハット 下 
#define	SDLINPUT_CTRL_HAT_LEFT		(35)	// コントローラのハット 左 
#define	SDLINPUT_CTRL_AXIS			(64)	// コントローラの軸の先頭。64 + 軸の番号 * 2（−側）、+1（＋側）
#define	SDLINPUT_CTRL_AXIS_MAX		(16)	// コントローラの軸の数 
#define	SDLINPUT_AXIS_THRESHOLD		(16384)	// 軸を倒したとみなす値（最大の半分）
#define	SDLINPUT_MOUSE_BUTTON_MAX	(5)		// マウスのボタンの番号の数（0〜4）
#define	SDLINPUT_SENS_DEFAULT		(100)	// マウスの感度の標準値（百分率）

namespace c62emu {

// 定義が使う入力デバイス 
enum SDLInputSrc {
	SDLINPUT_SRC_NONE = 0,		// 未定義（無反応） 
	SDLINPUT_SRC_CONTROLLER,
	SDLINPUT_SRC_KEYBOARD,
	SDLINPUT_SRC_MOUSE,
	SDLINPUT_SRC_COUNT
};

// パッドの定義（padXX）。button は C62EMU_KP_* の ID で引く。-1 は割り当てなし 
struct SDLPADDEF {
	SDLInputSrc src;
	s32 button[SDLINPUT_PAD_BUTTONS];
};

// マウスの定義（mouseXX） 
struct SDLMOUSEDEF {
	s32 sens;					// 感度。百分率（100=等倍） 
};

class SDLInput : public IInput {
public:
	SDLInput();
	virtual ~SDLInput();

	virtual s32 init() override;
	virtual void shutdown() override;

	// IInput
	virtual bool isPadButtonDown(s32 padId, s32 button) override;
	virtual bool isMouseButtonDown(s32 mouseId, s32 button) override;
	virtual void getMouseDelta(s32 mouseId, s32 *dx, s32 *dy) override;

	void updateJoystickStatus();
	void setPad(s32 padId, const SDLPADDEF *def);
	void setMouse(s32 mouseId, const SDLMOUSEDEF *def);

private:
	void OpenJoysticks();
	void CloseJoysticks();

	bool mInited;
	bool mPadValid[C62EMU_KP_PAD_MAX];
	SDLPADDEF mPad[C62EMU_KP_PAD_MAX];
	bool mMouseValid[C62EMU_KP_MOUSE_MAX];
	SDLMOUSEDEF mMouse[C62EMU_KP_MOUSE_MAX];
	s32 mAcc[C62EMU_KP_MOUSE_MAX][2];			// 移動量の端数（感度を掛けた値。1/100 カウント単位） 
	struct _SDL_Joystick *mJoy[C62EMU_KP_PAD_MAX];
};

}	// c62emu


#endif	// __C62EMU_SDL2_INPUT_H__

