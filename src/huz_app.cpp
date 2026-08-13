//--------------------------------------------------------------------------------------------------
// File		: huz_app.cpp
// Desc		: アプリメイン  
//--------------------------------------------------------------------------------------------------
#include "huz_app.h"
#include "common/config.h"

#define	APP_NAME	"huz"
#define	APP_VERSION	"0.0.1"
#define	APP_TITLE	APP_NAME " v" APP_VERSION


namespace c62emu {

//--------------------------------------------------------------------------------------------------
// huzApp
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
huzApp::huzApp()
{
	mMachine = nullptr;
	mWindow = nullptr;
	mInput = nullptr;
	mAudio = nullptr;
	mPlatform = nullptr;
	mGraphics = nullptr;
	mInitialized = false;
}
//--------------------------------------------------------------------------------------------------
// ~huzApp
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
huzApp::~huzApp()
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
s32 huzApp::init()
{
	if (mInitialized) {
		return (0);
	}

	// コンフィグロード  
	C62EMU_CONFIG->load();
	
	s32 result;
	s32 scale = C62EMU_CONFIG->getInt("video", "window_scale", 2);
	s32 w = 256 * scale;
	s32 h = 240 * scale;
	bool fullscreen = C62EMU_CONFIG->getBool("video", "use_fullscreen", false);

	// ウィンドウ初期化 
	mWindow = new SDLWindow();
	result = mWindow->init(w, h, APP_TITLE);
	if (result < 0) {
		return (-1);
	}

	// プラットフォーム生成 
	mPlatform = new SDLPlatform();
	mPlatform->setWindow(mWindow);
	mPlatform->setInput(mInput);
	mPlatform->setAudio(mAudio);

	// レンダラ 
	mGraphics = new D3D12Graphics();
	result = mGraphics->init(mWindow->nativeHandle(), w, h, fullscreen);
	if (result < 0) {
		return (-1);
	}

	// エミュレータ本体を生成  
	mMachine = new Machine(mInput);
	mInitialized = true;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::shutdown()
{
	if (mInitialized) {
		if (mMachine) {
			delete mMachine;
		}
		if (mPlatform) {
			delete mPlatform;
		}
		if (mAudio) {
			delete mAudio;
		}
		if (mInput) {
			delete mInput;
		}
		if (mWindow) {
			delete mWindow;
		}
		mInitialized = false;
	}
}
//--------------------------------------------------------------------------------------------------
// run
// Desc		: 処理 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::run()
{
	if (!mInitialized) {
		return;
	}

	while (mPlatform->isRunning()) {
		mPlatform->pumpEvents();
		mMachine->run();
		mGraphics->drawFrame(0.0);
	}
}
	
}	// c62emu



