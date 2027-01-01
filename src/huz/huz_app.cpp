//--------------------------------------------------------------------------------------------------
// File		: huz_app.cpp
// Desc		: アプリメイン  
//--------------------------------------------------------------------------------------------------
#include "huz/huz_app.h"
#include "common/profile.h"
#include "common/config.h"
#include "common/file.h"
#include "common/logger.h"
#include "debug/debug_protocol.h"
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#define	APP_NAME	"huz"
#define	APP_VERSION	"0.0.1"
#define	APP_TITLE	APP_NAME " v" APP_VERSION


// 入力定義の名前。padXY、mouseXY は、X が口（0、1）、Y が口ごとの番号（0〜5）。
// 定義の番号（padId、mouseId）は、X * 6 + Y（pad00〜pad05 が 0〜5、pad10〜pad15 が 6〜11）
#define	HUZ_DEF_PER_PORT	(6)
// マルチタップの定義の数（tap0〜tap3）
#define	HUZ_TAP_MAX			(4)

namespace c62emu {

// パッドの定義のボタンのキー名と、ボタンID 
struct HUZBUTTON {
	const char	*key;
	s32	id;
};
static const HUZBUTTON sButtonTable[] = {
	{ "b1",		C62EMU_KP_B1 },
	{ "b2",		C62EMU_KP_B2 },
	{ "b3",		C62EMU_KP_B3 },
	{ "b4",		C62EMU_KP_B4 },
	{ "b5",		C62EMU_KP_B5 },
	{ "b6",		C62EMU_KP_B6 },
	{ "sel",	C62EMU_KP_SEL },
	{ "run",	C62EMU_KP_RUN },
	{ "u",		C62EMU_KP_U },
	{ "r",		C62EMU_KP_R },
	{ "d",		C62EMU_KP_D },
	{ "l",		C62EMU_KP_L },
	{ "mode1",	C62EMU_KP_MODE1 },
	{ "mode2",	C62EMU_KP_MODE2 },
};


//--------------------------------------------------------------------------------------------------
// MakeDefName
// Desc		: 定義の番号から、定義の名前を作る（pad00、mouse15 など） 
// Param	: 出力先（16バイト以上） 
//			: 接頭辞（"pad"、"mouse"） 
//			: 定義の番号（0〜11） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
static void MakeDefName(char *out, const char *prefix, s32 id)
{
	snprintf(out, 16, "%s%d%d", prefix, id / HUZ_DEF_PER_PORT, id % HUZ_DEF_PER_PORT);
}
//--------------------------------------------------------------------------------------------------
// FindDefId
// Desc		: 定義の名前から、定義の番号を探す。名前を作って比べる（文字列を解析しない） 
// Param	: 接頭辞（"pad"、"mouse"） 
//			: 名前 
// Return	: 定義の番号（0〜11） 
//			: -1=見つからない 
//--------------------------------------------------------------------------------------------------
static s32 FindDefId(const char *prefix, const std::string &name)
{
	char buf[16];
	for (s32 i = 0; i < C62EMU_KP_PAD_MAX; i++) {
		MakeDefName(buf, prefix, i);
		if (name == buf) {
			return (i);
		}
	}
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// ResolveDevice
// Desc		: 名前から、つなぐ装置を決める。padXY はパッド、mouseXY はマウス。それ以外は、なし 
// Param	: 名前 
// Return	: 装置 
//--------------------------------------------------------------------------------------------------
static KPORTDEV ResolveDevice(const std::string &name)
{
	KPORTDEV dev;
	dev.dev = KPORT_DEV_NONE;
	dev.id = 0;

	s32 id = FindDefId("pad", name);
	if (id >= 0) {
		dev.dev = KPORT_DEV_PAD;
		dev.id = (u32)id;
		return (dev);
	}
	id = FindDefId("mouse", name);
	if (id >= 0) {
		dev.dev = KPORT_DEV_MOUSE;
		dev.id = (u32)id;
	}
	return (dev);
}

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
	mVdcSelector = nullptr;
	mSupRasterizer[0] = nullptr;
	mSupRasterizer[1] = nullptr;
	mAurRasterizer = nullptr;
	mKingRasterizer = nullptr;
	mRainRasterizer = nullptr;
	mAudioMixer = nullptr;
	mCdMedia = nullptr;
	mPioHost = nullptr;
	mBackup[0] = nullptr;
	mBackup[1] = nullptr;
	mDebugServer = nullptr;
	mControlServer = nullptr;
	mInitialized = false;
	memset(mKport, 0, sizeof(mKport));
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
// Param	: 設定ファイルのパス。nullptr なら、いつものファイル（c62emu.cfg） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 huzApp::init(const char *configPath)
{
	if (mInitialized) {
		return (0);
	}

	// コンフィグロード。いつものファイルは、なくても、既定の値で動く。指定されたファイルが読めないのは、間違い 
	if ((C62EMU_CONFIG->load(configPath) < 0) && (configPath != nullptr)) {
		return (-1);
	}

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

	// タイマー 
	mTimer = new SDLTimer();

	// 入力 
	result = InitInput();
	if (result < 0) {
		return (-1);
	}
	LoadKportSetting();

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

	// Vce
	mVce = CreateNtVce(mGraphics);
	if (!mVce) {
		return (-1);
	}

	// ラスタライザ 
	{
		// 7up
		for (s32 i = 0; i < 2; i++) {
			mSupRasterizer[i] = CreateSupRasterizer(mGraphics);
			if (!mSupRasterizer[i]) {
				return (-1);
			}
		}

		// Aurora 
		mAurRasterizer = CreateAurRasterizer(mGraphics);
		if (!mAurRasterizer) {
			return (-1);
		}

		// KING
		mKingRasterizer = CreateKingRasterizer(mGraphics);
		if (!mKingRasterizer) {
			return (-1);
		}

		// RAINBOW
		mRainRasterizer = CreateRainRasterizer(mGraphics);
		if (!mRainRasterizer) {
			return (-1);
		}
	}

	// Vdcセレクター 
	{
		mVdcSelector = CreateNtVdcSelector(mGraphics);
		if (!mVdcSelector) {
			return (-1);
		}

		// アタッチ 
		mVdcSelector->attachSupA(mSupRasterizer[0]);
		mVdcSelector->attachSupB(mSupRasterizer[1]);
		mVdcSelector->attachAurora(mAurRasterizer);
	}

	// RAINBOW はフレームの先頭を知らないので、KING のフレーム終端の通知を受ける 
	mKingRasterizer->setFrameListener(mRainRasterizer);

	// エミュレータ本体を生成  
	mMachine = new Machine(
		mVce,
		mVdcSelector,
		mSupRasterizer[0],
		mSupRasterizer[1],
		mAurRasterizer,
		mKingRasterizer,
		mRainRasterizer,
		mAudioMixer,
		mInput,
		mKport);

	// ROM 
	LoadRom();

	// CD 
	LoadCdrom();

	// デバッガの待ち受け 
	InitBackup();
	InitDebugServer();
	InitControlServer();

	// テスト 
	mGraphics->switchVideoOutSource(AsVideoOutSource(mVce));
	mAudio->attachSource(mAudioMixer);

	// OK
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
		if (mControlServer) {
			delete mControlServer;
			mControlServer = nullptr;
		}

		// デバッガは、マシンの PIO を使うので、先に破棄 
		if (mDebugServer) {
			delete mDebugServer;
			mDebugServer = nullptr;
		}
		if (mPioHost) {
			delete mPioHost;
			mPioHost = nullptr;
		}
		for (u32 i = 0; i < PIO_HOST_BACKUP_COUNT; i++) {
			if (mBackup[i]) {
				delete mBackup[i];
				mBackup[i] = nullptr;
			}
		}
		if (mMachine) {
			delete mMachine;
			mMachine = nullptr;
		}
		if (mCdMedia) {
			delete mCdMedia;
			mCdMedia = nullptr;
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
		if (mKingRasterizer) {
			mKingRasterizer->setFrameListener(nullptr);
		}
		if (mRainRasterizer) {
			delete mRainRasterizer;
			mRainRasterizer = nullptr;
		}
		if (mKingRasterizer) {
			delete mKingRasterizer;
			mKingRasterizer = nullptr;
		}
		if (mAurRasterizer) {
			delete mAurRasterizer;
			mAurRasterizer = nullptr;
		}
		for (s32 i = 0; i < 2; i++) {
			if (mSupRasterizer[i]) {
				delete mSupRasterizer[i];
				mSupRasterizer[i] = nullptr;
			}
		}
		if (mVdcSelector) {
			delete mVdcSelector;
			mVdcSelector = nullptr;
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

	// 遅れは次のフレームに持ち越す。捨てると、そのぶん音が足りなくなって途切れる 
	const double frameTime = 1.0 / 60.0;
	const double maxLate = 0.1;		// これより遅れたら、追いつくのをあきらめる（秒） 
	const s32 maxSkip = 5;			// 描画を続けてとばす回数の上限 
	double late = 0.0;				// 予定からの遅れ（秒）。負なら進んでいる 
	double drawDelta = 0.0;			// 前の描画からの時間（秒） 
	s32 skip = 0;
	mTimer->tick();

	while (mPlatform->isRunning()) {
		mPlatform->pumpEvents();
		mPioHost->update();
		if (mDebugServer && mDebugServer->update()) {
			mMachine->reset();
			mDebugServer->onReset();
		}
		if (mControlServer) {
			mControlServer->update();
		}
		{
			C62EMU_PROFILE_SCOPE(profile::gMachine);
			mMachine->run();
		}

		double elapsedTime = mTimer->tick();
		late += elapsedTime - frameTime;
		drawDelta += elapsedTime;

		if (late < 0.0) {

			// 進んでいるので待つ。1ミリ秒未満の端数は、次のフレームに持ち越す 
			C62EMU_PROFILE_SCOPE(profile::gSleep);
			mTimer->sleep((u32)(-late * 1000));
			elapsedTime = mTimer->tick();
			late += elapsedTime;
			drawDelta += elapsedTime;
		}
		else if (late > maxLate) {
			late = 0.0;
		}
		else if ((late >= frameTime) && (skip < maxSkip)) {

			// 1フレーム以上遅れている。描画をとばして追いつく 
			skip++;
			continue;
		}

		skip = 0;
		{
			C62EMU_PROFILE_SCOPE(profile::gDraw);
			mGraphics->drawFrame(drawDelta);
		}
		drawDelta = 0.0;
	}

}
//--------------------------------------------------------------------------------------------------
// onControlDisc
// Desc		: 外のアプリから、ディスクの交換を頼まれた 
// Param	: .cde のパス。空なら、取り出す 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool huzApp::onControlDisc(const std::string &path)
{
	// ドライブをつないでいないときは、入れられない 
	if (!C62EMU_CONFIG->getBool("cdrom", "drive", true)) {
		return (false);
	}
	return (SetDisc(path));
}
//--------------------------------------------------------------------------------------------------
// onControlReset
// Desc		: 外のアプリから、リセットを頼まれた 
// Param	: なし 
// Return	: 成功なら true 
//--------------------------------------------------------------------------------------------------
bool huzApp::onControlReset()
{
	// デバッガは、自分が頼んだリセットだけを知っている。横からリセットすると、話が食い違う 
	if (mDebugServer && mDebugServer->isConnected()) {
		return (false);
	}
	mMachine->reset();
	return (true);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// InitInput
// Desc		: 入力を作って、設定のパッドとマウスの定義を渡す 
//			: パッドは [padXY]、マウスは [mouseXY] のセクション（XY は 00〜05、10〜15）。
//			: 数字だけで書く（SDL の名前の文字列は使わない）。キーがなければ、割り当てなし 
//			:   input : "controller"、"keyboard"、"mouse"（パッド）、"mouse"（マウス）。ないものは未定義 
//			:   b1〜b6、sel、run、u、r、d、l、mode1、mode2 : パッドのボタンの番号（SDLInput の説明を参照） 
//			:   sens  : マウスの感度（百分率） 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 huzApp::InitInput()
{
	mInput = new SDLInput();
	if (mInput->init() < 0) {
		return (-1);
	}

	char name[16];
	for (s32 i = 0; i < C62EMU_KP_PAD_MAX; i++) {
		MakeDefName(name, "pad", i);
		std::string src = C62EMU_CONFIG->getString(name, "input", "");

		SDLPADDEF def;
		def.src = SDLINPUT_SRC_NONE;
		if (src == "controller") {
			def.src = SDLINPUT_SRC_CONTROLLER;
		}
		else if (src == "keyboard") {
			def.src = SDLINPUT_SRC_KEYBOARD;
		}
		else if (src == "mouse") {
			def.src = SDLINPUT_SRC_MOUSE;
		}
		if (def.src == SDLINPUT_SRC_NONE) {
			mInput->setPad(i, nullptr);
			continue;
		}

		for (s32 b = 0; b < SDLINPUT_PAD_BUTTONS; b++) {
			def.button[b] = -1;
		}
		for (u32 b = 0; b < sizeof(sButtonTable) / sizeof(sButtonTable[0]); b++) {
			def.button[sButtonTable[b].id] = C62EMU_CONFIG->getInt(name, sButtonTable[b].key, -1);
		}
		mInput->setPad(i, &def);
	}

	for (s32 i = 0; i < C62EMU_KP_MOUSE_MAX; i++) {
		MakeDefName(name, "mouse", i);
		if (C62EMU_CONFIG->getString(name, "input", "") != "mouse") {
			mInput->setMouse(i, nullptr);
			continue;
		}
		SDLMOUSEDEF def;
		def.sens = C62EMU_CONFIG->getInt(name, "sens", SDLINPUT_SENS_DEFAULT);
		mInput->setMouse(i, &def);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// LoadKportSetting
// Desc		: 設定から、K-PORT の口ごとの設定を作る 
//			: [kp0]、[kp1] の dev に、つなぐ装置の名前を書く。
//			:   padXY、mouseXY : パッド、マウスの定義の名前 
//			:   tapN（N=0〜3） : マルチタップ。[tapN] の "0"〜"5" に、コネクタ番号ごとの定義の名前を書く 
//			: 空のコネクタは、なし。コネクタの数は、定義のある一番大きい番号 + 1 
//			: dev がない、名前が見つからない口は、なにもつながない 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::LoadKportSetting()
{
	char section[16];
	for (s32 port = 0; port < KPORT_PORT_COUNT; port++) {
		snprintf(section, sizeof(section), "kp%d", port);
		std::string dev = C62EMU_CONFIG->getString(section, "dev", "");

		KPORTSETTING *set = &mKport[port];
		memset(set, 0, sizeof(*set));
		set->dev = KPORT_DEV_NONE;

		// マルチタップ 
		s32 tap = -1;
		char tapName[16];
		for (s32 i = 0; i < HUZ_TAP_MAX; i++) {
			snprintf(tapName, sizeof(tapName), "tap%d", i);
			if (dev == tapName) {
				tap = i;
				break;
			}
		}
		if (tap >= 0) {
			set->dev = KPORT_DEV_MULTITAP;
			char key[16];
			for (u32 c = 0; c < KPORT_TAP_MAX; c++) {
				snprintf(key, sizeof(key), "%u", c);
				set->tap[c] = ResolveDevice(C62EMU_CONFIG->getString(tapName, key, ""));
				if (set->tap[c].dev != KPORT_DEV_NONE) {
					set->taps = c + 1;
				}
			}
			continue;
		}

		// パッド、マウス 
		KPORTDEV unit = ResolveDevice(dev);
		set->dev = unit.dev;
		set->id = unit.id;
	}
}	
//--------------------------------------------------------------------------------------------------
// LoadRom
// Desc		: 設定の [rom] の path のファイルを読んで、マシンに渡す 
//			: path がない、読めない、空、1Mバイトより大きい、のときは、警告を出して、ROMなしで進む 
//			: （ROM の領域は、取り付けのない領域と同じ扱いになる） 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::LoadRom()
{
	std::string path = C62EMU_CONFIG->getString("rom", "path", "");
	if (path.empty()) {
		C62EMU_LOG_WARN("huz", "[rom] path is not set. running without ROM.");
		return;
	}

	FILE *fp = fileOpen(path.c_str(), "rb");
	if (!fp) {
		C62EMU_LOG_WARN("huz", "cannot open ROM: %s. running without ROM.", path.c_str());
		return;
	}
	std::vector<u8> data;
	u8 buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), fp)) > 0) {
		data.insert(data.end(), buf, buf + n);
		if (data.size() > BUS_ROM_IMAGE_SIZE) {
			break;
		}
	}
	fclose(fp);

	if (data.empty()) {
		C62EMU_LOG_WARN("huz", "ROM is empty: %s. running without ROM.", path.c_str());
		return;
	}
	if (data.size() > BUS_ROM_IMAGE_SIZE) {
		C62EMU_LOG_WARN("huz", "ROM is larger than %u bytes: %s. running without ROM.",
			(u32)BUS_ROM_IMAGE_SIZE, path.c_str());
		return;
	}

	mMachine->setRom(data.data(), (u32)data.size());
	C62EMU_LOG_INFO("huz", "ROM loaded: %s (%u bytes)", path.c_str(), (u32)data.size());
}
//--------------------------------------------------------------------------------------------------
// LoadCdrom
// Desc		: 設定の [cdrom] を見て、CD-ROM ドライブをつなぐ。cde があれば、入れておく 
//			: drive が false なら、ドライブをつながない 
//			: speed は、読む速さ（倍速）。ないときは 0 で、待たない。seek_min と seek_max は、頭の移動の時間（ミリ秒）
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::LoadCdrom()
{
	if (!C62EMU_CONFIG->getBool("cdrom", "drive", true)) {
		return;
	}
	mMachine->attachCdrom(nullptr);
	s32 speed = C62EMU_CONFIG->getInt("cdrom", "speed", 0);
	s32 seekMin = C62EMU_CONFIG->getInt("cdrom", "seek_min", SCSI_CDROM_SEEK_MIN_MS);
	s32 seekMax = C62EMU_CONFIG->getInt("cdrom", "seek_max", SCSI_CDROM_SEEK_MAX_MS);
	if ((speed > 0) && (seekMin >= 0) && (seekMax >= 0)) {
		mMachine->setCdromSpeed((u32)speed, (u32)seekMin, (u32)seekMax);
		C62EMU_LOG_INFO("huz", "CD-ROM speed: x%d, seek %d-%d ms", speed, seekMin, seekMax);
	}
	std::string path = C62EMU_CONFIG->getString("cdrom", "cde", "");
	if (!path.empty()) {
		SetDisc(path);
	}
}
//--------------------------------------------------------------------------------------------------
// SetDisc
// Desc		: ディスクを入れ替える 
// Param	: .cde のパス。空なら、取り出す 
// Return	: 成功なら true。失敗なら、前のディスクのまま 
//--------------------------------------------------------------------------------------------------
bool huzApp::SetDisc(const std::string &path)
{
	CdeMedia *media = nullptr;
	if (!path.empty()) {
		media = new CdeMedia();
		if (!media->load(path.c_str())) {
			C62EMU_LOG_WARN("huz", "cannot load CDE: %s", path.c_str());
			delete media;
			return (false);
		}
		C62EMU_LOG_INFO("huz", "CDE loaded: %s (%u tracks, %u sectors)", path.c_str(),
			media->trackCount(), media->sectorCount());
	}
	else {
		C62EMU_LOG_INFO("huz", "CD ejected.");
	}

	// 先に入れ替えてから、前のものを破棄する 
	mMachine->changeDisc(media);
	delete mCdMedia;
	mCdMedia = media;
	return (true);
}
//--------------------------------------------------------------------------------------------------
// InitControlServer
// Desc		: 設定の [control] の enable が true なら、外のアプリ（マニピュレータ）の待ち受けを始める 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::InitControlServer()
{
	if (!C62EMU_CONFIG->getBool("control", "enable", false)) {
		return;
	}
	s32 port = C62EMU_CONFIG->getInt("control", "port", CONTROL_PORT_DEFAULT);
	mControlServer = new ControlServer(this);
	if ((port <= 0) || !mControlServer->open((u32)port)) {
		C62EMU_LOG_WARN("huz", "cannot open control port: %d. running without control.", port);
		delete mControlServer;
		mControlServer = nullptr;
	}
}
//--------------------------------------------------------------------------------------------------
// InitBackup
// Desc		: ホストの役を作って、設定の [backup] のファイルを、バックアップメモリとしてつなぐ 
//			:   sram     : 内蔵のファイル。ないときは PCFXBACK.RAM 
//			:   card     : カードのファイル。ないときは PCFXCARD.RAM 
//			:   cardSize : カードのファイルを新しく作るときの大きさ（KB）。ないときは 128 
//			: 空の文字列なら、つながない。ファイルがなければ作る。使えないときは、警告を出して、なしで進む 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::InitBackup()
{
	static const char *const key[PIO_HOST_BACKUP_COUNT] = { "sram", "card" };
	static const char *const defaultPath[PIO_HOST_BACKUP_COUNT] = { "PCFXBACK.RAM", "PCFXCARD.RAM" };

	mPioHost = new PioHost(mMachine->pioHost());
	for (u32 i = 0; i < PIO_HOST_BACKUP_COUNT; i++) {
		std::string path = C62EMU_CONFIG->getString("backup", key[i], defaultPath[i]);
		if (path.empty()) {
			continue;
		}
		s32 size = (i == 0) ? 32 : C62EMU_CONFIG->getInt("backup", "cardSize", 128);
		mBackup[i] = new BackupFile();
		if (!mBackup[i]->open(path.c_str(), (i == 0) ? BackupFile::KIND_SRAM : BackupFile::KIND_CARD, (u32)size)) {
			C62EMU_LOG_WARN("huz", "running without backup memory (%s).", key[i]);
			delete mBackup[i];
			mBackup[i] = nullptr;
			continue;
		}
		mPioHost->setBackup(i, mBackup[i]);
		C62EMU_LOG_INFO("huz", "backup memory (%s): %s (%u bytes)", key[i], path.c_str(), mBackup[i]->size());
	}
}
//--------------------------------------------------------------------------------------------------
// InitDebugServer
// Desc		: 設定の [debugger] の enable が true なら、デバッガ（huzdb など）の待ち受けを始める 
//			: 始められないときは、警告を出して、デバッガなしで進む 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void huzApp::InitDebugServer()
{
	if (!C62EMU_CONFIG->getBool("debugger", "enable", false)) {
		return;
	}
	s32 port = C62EMU_CONFIG->getInt("debugger", "port", DEBUG_PORT_DEFAULT);
	mDebugServer = new DebugServer(mPioHost);
	if ((port <= 0) || !mDebugServer->open((u32)port)) {
		C62EMU_LOG_WARN("huz", "cannot open debugger port: %d. running without debugger.", port);
		delete mDebugServer;
		mDebugServer = nullptr;
		return;
	}
	C62EMU_LOG_INFO("huz", "waiting for debugger: 127.0.0.1:%u", mDebugServer->port());
}
}	// c62emu
