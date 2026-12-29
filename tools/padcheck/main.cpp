//--------------------------------------------------------------------------------------------------
// File		: main.cpp
// Desc		: コントローラとキーボードの番号を調べる
//			: 押したものの番号を、画面とウィンドウのタイトルに表示する。
//			: 番号は、huz の設定ファイル（c62emu.cfg）の padXX に、そのまま書ける（sdl2_input.h の説明を参照）
// 使い方	: 実行して、出てきたウィンドウを選んだまま、ボタンやキーを押す。ウィンドウを閉じると終わる 
//			:   controller button 0 on	... ボタン。離すと off。押したままのスイッチは、on のまま 
//			:   controller hat 32 (up)	... ハット（十字キー）
//			:   controller axis 66 (axis 1 -)	... 軸。設定に書くのは、前の番号（この例では 66）
//			:   keyboard 29 (Z)			... キー 
//--------------------------------------------------------------------------------------------------
#include "platform/sdl2/sdl2_input.h"
#include <SDL2/SDL.h>
#include <stdio.h>

#define	WINDOW_W		(480)
#define	WINDOW_H		(120)
#define	TEXT_SIZE		(256)

// ハットの向きと、設定に書く番号 
struct HATNAME {
	Uint8		bit;
	int			number;
	const char	*name;
};
static const HATNAME sHats[] = {
	{ SDL_HAT_UP,		SDLINPUT_CTRL_HAT_UP,		"up" },
	{ SDL_HAT_RIGHT,	SDLINPUT_CTRL_HAT_RIGHT,	"right" },
	{ SDL_HAT_DOWN,		SDLINPUT_CTRL_HAT_DOWN,		"down" },
	{ SDL_HAT_LEFT,		SDLINPUT_CTRL_HAT_LEFT,		"left" },
};

//--------------------------------------------------------------------------------------------------
// Show
// Desc		: 画面とウィンドウのタイトルに表示する
// Param	: ウィンドウ
//			: 文字列
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void Show(SDL_Window *window, const char *text)
{
	printf("%s\n", text);
	fflush(stdout);
	SDL_SetWindowTitle(window, text);
}
//--------------------------------------------------------------------------------------------------
// OnDeviceAdded
// Desc		: つながったコントローラを開いて、名前を表示する。起動のときにつながっているものにも呼ばれる
// Param	: ウィンドウ
//			: コントローラの番号（接続順）
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void OnDeviceAdded(SDL_Window *window, int index)
{
	SDL_Joystick *js = SDL_JoystickOpen(index);
	if (!js) {
		printf("cannot open controller %d: %s\n", index, SDL_GetError());
		return;
	}
	const char *name = SDL_JoystickName(js);
	char text[TEXT_SIZE];
	snprintf(text, sizeof(text), "controller %d: %s (buttons=%d hats=%d axes=%d)",
		index, name ? name : "?", SDL_JoystickNumButtons(js), SDL_JoystickNumHats(js), SDL_JoystickNumAxes(js));
	Show(window, text);
}
//--------------------------------------------------------------------------------------------------
// OnHat
// Desc		: ハットの向きを表示する
// Param	: ウィンドウ
//			: ハットの状態
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void OnHat(SDL_Window *window, Uint8 value)
{
	char text[TEXT_SIZE];
	for (const HATNAME &hat : sHats) {
		if ((value & hat.bit) != 0) {
			snprintf(text, sizeof(text), "controller hat %d (%s)", hat.number, hat.name);
			Show(window, text);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// OnAxis
// Desc		: 軸を倒したことを表示する。倒した向きが変わったときだけ出す
// Param	: ウィンドウ
//			: 軸の番号
//			: 軸の値
// Return	: なし
//--------------------------------------------------------------------------------------------------
static void OnAxis(SDL_Window *window, int axis, int value)
{
	static int sDirection[SDLINPUT_CTRL_AXIS_MAX];		// -1、0（中央）、1 
	if (axis >= SDLINPUT_CTRL_AXIS_MAX) {
		return;
	}
	int direction = 0;
	if (value > SDLINPUT_AXIS_THRESHOLD) {
		direction = 1;
	}
	else if (value < -SDLINPUT_AXIS_THRESHOLD) {
		direction = -1;
	}
	if (direction == sDirection[axis]) {
		return;
	}
	sDirection[axis] = direction;
	if (direction != 0) {
		char text[TEXT_SIZE];
		snprintf(text, sizeof(text), "controller axis %d (axis %d %c)",
			SDLINPUT_CTRL_AXIS + axis * 2 + ((direction > 0) ? 1 : 0), axis, (direction > 0) ? '+' : '-');
		Show(window, text);
	}
}
//--------------------------------------------------------------------------------------------------
// main
// Desc		: エントリ
// Param	: おまじない
//			: おまじない
// Return	: 0=正常
//--------------------------------------------------------------------------------------------------
int main(int argc, char *argv[])
{
	(void)argc;
	(void)argv;
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
		fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
		return (1);
	}
	SDL_Window *window = SDL_CreateWindow(
		"padcheck", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, WINDOW_W, WINDOW_H, 0);
	if (!window) {
		fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
		SDL_Quit();
		return (1);
	}
	printf("controllers: %d\n", SDL_NumJoysticks());
	fflush(stdout);

	char text[TEXT_SIZE];
	bool isRunning = true;
	SDL_Event ev;
	while (isRunning && SDL_WaitEvent(&ev)) {
		switch (ev.type) {
		case SDL_QUIT:
			isRunning = false;
			break;

		case SDL_JOYDEVICEADDED:
			OnDeviceAdded(window, ev.jdevice.which);
			break;

		case SDL_JOYBUTTONDOWN:
		case SDL_JOYBUTTONUP:
			snprintf(text, sizeof(text), "controller button %d %s",
				ev.jbutton.button, (ev.type == SDL_JOYBUTTONDOWN) ? "on" : "off");
			Show(window, text);
			break;

		case SDL_JOYHATMOTION:
			OnHat(window, ev.jhat.value);
			break;

		case SDL_JOYAXISMOTION:
			OnAxis(window, ev.jaxis.axis, ev.jaxis.value);
			break;

		case SDL_KEYDOWN:
			// SDL のスキャンコードは、USB HID の Usage ID と同じ値 
			if (ev.key.repeat == 0) {
				snprintf(text, sizeof(text), "keyboard %d (%s)",
					(int)ev.key.keysym.scancode, SDL_GetScancodeName(ev.key.keysym.scancode));
				Show(window, text);
			}
			break;

		default:
			break;
		}
	}

	// 開いたコントローラは、SDL_Quit() がまとめて閉じる 
	SDL_DestroyWindow(window);
	SDL_Quit();
	return (0);
}
