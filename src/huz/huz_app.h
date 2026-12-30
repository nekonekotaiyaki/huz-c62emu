//--------------------------------------------------------------------------------------------------
// File		: huz_app.h
// Desc		: アプリメイン  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_HUZ_APP_H__
#define	__C62EMU_HUZ_APP_H__

#include "common/types.h"
#include "platform/sdl2/sdl2_window.h"
#include "platform/sdl2/sdl2_input.h"
#include "platform/sdl2/sdl2_audio.h"
#include "platform/sdl2/sdl2_timer.h"
#include "platform/sdl2/sdl2_platform.h"
#include "render/d3d12/d3d12_graphics.h"
#include "devices/d3d12/nt_vce.h"
#include "devices/d3d12/nt_vdcsel.h"
#include "devices/d3d12/sup_rasterizer.h"
#include "devices/d3d12/king_rasterizer.h"
#include "devices/d3d12/rain_rasterizer.h"
#include "devices/d3d12/aur_rasterizer.h"
#include "devices/sdl2/sb_mixer.h"
#include "devices/cde/cde_media.h"
#include "devices/backup/backup_file.h"
#include "emu/machine.h"
#include "emu/kport/kport_reg.h"
#include "debug/control_server.h"
#include "debug/debug_server.h"
#include "debug/pio_host.h"

namespace c62emu {

class huzApp : public IControlListener {
public:
	huzApp();
	virtual ~huzApp();

	s32 init(const char *configPath);
	void shutdown(s32 mode);
	void run();

	// IControlListener 
	virtual bool onControlDisc(const std::string &path) override;
	virtual bool onControlReset() override;

private:
	s32 InitInput();
	void LoadKportSetting();
	void LoadRom();
	void LoadCdrom();
	void InitBackup();
	void InitDebugServer();
	void InitControlServer();
	bool SetDisc(const std::string &path);

	Machine	*mMachine;
	SDLWindow	*mWindow;
	SDLInput	*mInput;
	SDLAudio	*mAudio;
	SDLTimer	*mTimer;
	SDLPlatform	*mPlatform;
	D3D12Graphics	*mGraphics;
	NtVce			*mVce;
	NtVdcSelector	*mVdcSelector;
	SupRasterizer	*mSupRasterizer[2];
	AurRasterizer	*mAurRasterizer;
	KingRasterizer	*mKingRasterizer;
	RainRasterizer	*mRainRasterizer;
	SbMixer			*mAudioMixer;
	CdeMedia		*mCdMedia;		// 入っているディスク。なければ nullptr 
	KPORTSETTING	mKport[KPORT_PORT_COUNT];
	PioHost			*mPioHost;
	BackupFile		*mBackup[PIO_HOST_BACKUP_COUNT];	// 内蔵、カード。使えないときは nullptr 
	DebugServer		*mDebugServer;	// 設定で有効なときだけ作る 
	ControlServer	*mControlServer;	// 設定で有効なときだけ作る 
	bool	mInitialized;
};

}	// c62emu

#endif	// __C62EMU_HUZ_APP_H__

