//--------------------------------------------------------------------------------------------------
// File		: huz_app.cpp
// Desc		: アプリメイン  
//--------------------------------------------------------------------------------------------------
#include "huz/huz_app.h"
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
	mTimer = nullptr;
	mPlatform = nullptr;
	mGraphics = nullptr;
	mVce = nullptr;
	mRasterizer = nullptr;
	mAudioMixer = nullptr;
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
	// 強制削除 
	shutdown(0);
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

	// オーディオミキサー作成 
	mAudioMixer = CreateSbMixer();
	if (!mAudioMixer) {
		return (-1);
	}

	// オーディオプレットフォーム初期化 
	mAudio = new SDLAudio();
	result = mAudio->init(44100, 2);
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

	// ビデオカラーエンコーダーを作っておく 
	mVce = CreateNtVce(mGraphics);
	if (!mVce) {
		return (-1);
	}

	// ラスタライザ 
	mRasterizer = CreateAurRasterizer(mGraphics);

	// テスト 
	mGraphics->switchVideoOutSource(AsVideoOutSource(mVce));
	mAudio->attachSource(mAudioMixer);

	// タイマー 
	mTimer = new SDLTimer();

	// エミュレータ本体を生成  
	mMachine = new Machine(
		mVce,
		mRasterizer,
		mAudioMixer,
		mInput);
	mInitialized = true;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: 0のときは強制削除  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::shutdown(s32 mode)
{
	// モードが非ゼロで初期化されていないなら何もしない 
	if (mode && !mInitialized) {
		return;
	}

	// 0のとき、あるいは初期化済の時に削除が走る 
	if (!mode || mInitialized) {
		if (mMachine) {
			delete mMachine;
			mMachine = nullptr;
		}
		if (mAudioMixer) {

			// ソースをnull化しておく 
			if (mAudio) {
				mAudio->attachSource(nullptr);	// デタッチ 
			}

			// 破棄 
			delete mAudioMixer;
			mAudioMixer = nullptr;
		}
		if (mRasterizer) {
			delete mRasterizer;
			mRasterizer = nullptr;
		}
		if (mVce) {
			delete mVce;
			mVce = nullptr;
		}
		if (mGraphics) {
			delete mGraphics;
			mGraphics = nullptr;
		}
		if (mPlatform) {
			delete mPlatform;
			mPlatform = nullptr;
		}
		if (mTimer) {
			delete mTimer;
			mTimer = nullptr;
		}
		if (mAudio) {
			delete mAudio;
			mAudio = nullptr;
		}
		if (mInput) {
			delete mInput;
			mInput = nullptr;
		}
		if (mWindow) {
			delete mWindow;
			mWindow = nullptr;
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

	// マシンをリセット 
	mMachine->reset();

	const double frameTime = 1.0 / 60.0;
	while (mPlatform->isRunning()) {
		mPlatform->pumpEvents();
		mMachine->run();

		double elapsedTime = mTimer->tick();
		if (elapsedTime < frameTime) {
			mTimer->sleep((u32)((frameTime - elapsedTime) * 1000));
		}
		mGraphics->drawFrame(mTimer->tick());
	}

}
	
}	// c62emu



