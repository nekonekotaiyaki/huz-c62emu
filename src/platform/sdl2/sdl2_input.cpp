//--------------------------------------------------------------------------------------------------
// File		: sdl2_input.cpp
// Desc		: SDL2を使った入力処理 
//--------------------------------------------------------------------------------------------------
#include "sdl2_input.h"
#include "common/logger.h"
#include <SDL2/SDL.h>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// SDLInput
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLInput::SDLInput()
{
	mInited = false;
	for (s32 i = 0; i < C62EMU_KP_PAD_MAX; i++) {
		mPadValid[i] = false;
		mPad[i].src = SDLINPUT_SRC_NONE;
		for (s32 b = 0; b < SDLINPUT_PAD_BUTTONS; b++) {
			mPad[i].button[b] = -1;
		}
		mJoy[i] = nullptr;
	}
	for (s32 i = 0; i < C62EMU_KP_MOUSE_MAX; i++) {
		mMouseValid[i] = false;
		mMouse[i].sens = SDLINPUT_SENS_DEFAULT;
		mAcc[i][0] = 0;
		mAcc[i][1] = 0;
	}
}
//--------------------------------------------------------------------------------------------------
// ~SDLInput
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLInput::~SDLInput()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 	 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SDLInput::init()
{
	if (mInited) {
		return (0);
	}
	if (SDL_InitSubSystem(SDL_INIT_JOYSTICK) != 0) {
		C62EMU_LOG_ERROR("sdl2", "SDL_InitSubSystem joystick failed.: %s", SDL_GetError());
		return (-1);
	}
	mInited = true;
	OpenJoysticks();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了 
// Param	: なし 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
void SDLInput::shutdown()
{
	if (!mInited) {
		return;
	}
	CloseJoysticks();
	SDL_QuitSubSystem(SDL_INIT_JOYSTICK);
	mInited = false;
}

//--------------------------------------------------------------------------------------------------
// isPadButtonDown
// Desc		: パッドのボタンが押されたかどうか 
// Param	: パッドの定義の番号 
//			: ボタンID（C62EMU_KP_*） 
// Return	: 真=押された   
//			: 偽=押されていない 
//--------------------------------------------------------------------------------------------------
bool SDLInput::isPadButtonDown(s32 padId, s32 button)
{
	if ((padId < 0) || (padId >= C62EMU_KP_PAD_MAX) || !mPadValid[padId]) {
		return (false);
	}
	if ((button < 0) || (button >= SDLINPUT_PAD_BUTTONS)) {
		return (false);
	}
	s32 num = mPad[padId].button[button];
	if (num < 0) {
		return (false);
	}

	switch (mPad[padId].src) {
	case SDLINPUT_SRC_CONTROLLER: {
		SDL_Joystick *js = mJoy[padId];
		if (!js) {
			return (false);
		}
		if (num < SDLINPUT_CTRL_BUTTON_MAX) {
			return (SDL_JoystickGetButton(js, num) != 0);
		}

		// 軸。ない軸は0が返るので、押されていない扱いになる 
		s32 axis = num - SDLINPUT_CTRL_AXIS;
		if (axis >= 0) {
			if (axis >= SDLINPUT_CTRL_AXIS_MAX * 2) {
				return (false);
			}
			Sint16 value = SDL_JoystickGetAxis(js, axis >> 1);
			return (((axis & 1) != 0) ? (value > SDLINPUT_AXIS_THRESHOLD) : (value < -SDLINPUT_AXIS_THRESHOLD));
		}

		// ハット（十字キー）
		Uint8 hat = SDL_JoystickGetHat(js, 0);
		switch (num) {
		case SDLINPUT_CTRL_HAT_UP:		return ((hat & SDL_HAT_UP) != 0);
		case SDLINPUT_CTRL_HAT_RIGHT:	return ((hat & SDL_HAT_RIGHT) != 0);
		case SDLINPUT_CTRL_HAT_DOWN:	return ((hat & SDL_HAT_DOWN) != 0);
		case SDLINPUT_CTRL_HAT_LEFT:	return ((hat & SDL_HAT_LEFT) != 0);
		}
		return (false);
	}

	case SDLINPUT_SRC_KEYBOARD:
		// SDL のスキャンコードは、USB HID の Usage ID と同じ値 
		if (num >= SDL_NUM_SCANCODES) {
			return (false);
		}
		return (SDL_GetKeyboardState(nullptr)[num] != 0);

	case SDLINPUT_SRC_MOUSE:
		if (num >= SDLINPUT_MOUSE_BUTTON_MAX) {
			return (false);
		}
		return ((SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(num + 1)) != 0);

	default:
		break;
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// isMouseButtonDown
// Desc		: マウスのボタンが押されたかどうか 
// Param	: マウスの定義の番号 
//			: ボタンID（C62EMU_KP_MOUSE_*） 
// Return	: 真=押された   
//			: 偽=押されていない 
//--------------------------------------------------------------------------------------------------
bool SDLInput::isMouseButtonDown(s32 mouseId, s32 button)
{
	if ((mouseId < 0) || (mouseId >= C62EMU_KP_MOUSE_MAX) || !mMouseValid[mouseId]) {
		return (false);
	}
	Uint32 state = SDL_GetMouseState(nullptr, nullptr);
	if (button == C62EMU_KP_MOUSE_L) {
		return ((state & SDL_BUTTON_LMASK) != 0);
	}
	if (button == C62EMU_KP_MOUSE_R) {
		return ((state & SDL_BUTTON_RMASK) != 0);
	}
	return (false);
}
//--------------------------------------------------------------------------------------------------
// getMouseDelta
// Desc		: マウスの移動量 
//			: ホストの動きは1つ。定義されているすべてのマウスに、感度を掛けて足す。
//			: 感度で割り切れない端数は、次回に持ち越す 
// Param	: マウスの定義の番号 
//			: X の移動量の出力先 
//			: Y の移動量の出力先 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLInput::getMouseDelta(s32 mouseId, s32 *dx, s32 *dy)
{
	*dx = 0;
	*dy = 0;
	if ((mouseId < 0) || (mouseId >= C62EMU_KP_MOUSE_MAX) || !mMouseValid[mouseId]) {
		return;
	}

	int hx = 0;
	int hy = 0;
	SDL_GetRelativeMouseState(&hx, &hy);
	for (s32 i = 0; i < C62EMU_KP_MOUSE_MAX; i++) {
		if (mMouseValid[i]) {
			mAcc[i][0] += hx * mMouse[i].sens;
			mAcc[i][1] += hy * mMouse[i].sens;
		}
	}

	*dx = mAcc[mouseId][0] / 100;
	*dy = mAcc[mouseId][1] / 100;
	mAcc[mouseId][0] -= *dx * 100;
	mAcc[mouseId][1] -= *dy * 100;
}
//--------------------------------------------------------------------------------------------------
// updateJoystickStatus 
// Desc		: コントローラの接続の変化を反映する。開き直して、接続順に割り当て直す 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLInput::updateJoystickStatus()
{
	OpenJoysticks();
}

//--------------------------------------------------------------------------------------------------
// setPad
// Desc		: パッドの定義を設定する 
// Param	: パッドの定義の番号 
//			: 定義（nullptr=未定義） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLInput::setPad(s32 padId, const SDLPADDEF *def)
{
	if ((padId < 0) || (padId >= C62EMU_KP_PAD_MAX)) {
		return;
	}
	if (!def || ((s32)def->src <= SDLINPUT_SRC_NONE) || ((s32)def->src >= SDLINPUT_SRC_COUNT)) {
		mPadValid[padId] = false;
	}
	else {
		mPad[padId] = *def;
		mPadValid[padId] = true;
	}
	OpenJoysticks();
}
//--------------------------------------------------------------------------------------------------
// setMouse
// Desc		: マウスの定義を設定する 
// Param	: マウスの定義の番号 
//			: 定義（nullptr=未定義） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLInput::setMouse(s32 mouseId, const SDLMOUSEDEF *def)
{
	if ((mouseId < 0) || (mouseId >= C62EMU_KP_MOUSE_MAX)) {
		return;
	}
	mAcc[mouseId][0] = 0;
	mAcc[mouseId][1] = 0;
	if (!def) {
		mMouseValid[mouseId] = false;
		return;
	}
	mMouse[mouseId] = *def;
	mMouseValid[mouseId] = true;
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// OpenJoysticks
// Desc		: コントローラを開き直す。接続順の物理コントローラを、input=controller の定義に、
//			: 番号の小さい順に割り当てる。足りない定義は無反応 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLInput::OpenJoysticks()
{
	CloseJoysticks();
	if (!mInited) {
		return;
	}

	s32 count = SDL_NumJoysticks();
	s32 next = 0;
	for (s32 i = 0; i < C62EMU_KP_PAD_MAX && next < count; i++) {
		if (mPadValid[i] && mPad[i].src == SDLINPUT_SRC_CONTROLLER) {
			mJoy[i] = SDL_JoystickOpen(next);
			next++;
		}
	}
}
//--------------------------------------------------------------------------------------------------
// CloseJoysticks
// Desc		: 開いているコントローラを全部閉じる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLInput::CloseJoysticks()
{
	for (s32 i = 0; i < C62EMU_KP_PAD_MAX; i++) {
		if (mJoy[i]) {
			SDL_JoystickClose(mJoy[i]);
			mJoy[i] = nullptr;
		}
	}
}

}	// c62emu


