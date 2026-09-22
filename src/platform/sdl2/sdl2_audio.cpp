//--------------------------------------------------------------------------------------------------
// File		: sdl2_audio.cpp
// Desc		: SDL2を使ったオーディオ処理 
//--------------------------------------------------------------------------------------------------
#include "sdl2_audio.h"
#include "common/logger.h"
#include <string.h>
#include <stdio.h>

namespace c62emu {

// フォーマット名を返す関数  
static const char *GetFormatName(SDL_AudioFormat fmt);
const char *GetFormatName(SDL_AudioFormat fmt)
{
	switch (fmt) {
	case AUDIO_U8:     return "U8";
	case AUDIO_S8:     return "S8";
	case AUDIO_U16LSB: return "U16LSB";
	case AUDIO_S16LSB: return "S16LSB";
	case AUDIO_U16MSB: return "U16MSB";
	case AUDIO_S16MSB: return "S16MSB";
	case AUDIO_S32LSB: return "S32LSB";
	case AUDIO_S32MSB: return "S32MSB";
	case AUDIO_F32LSB: return "F32LSB";
	case AUDIO_F32MSB: return "F32MSB";
	}
	return "UNKNOWN";
}

//--------------------------------------------------------------------------------------------------
// コールバック 
//--------------------------------------------------------------------------------------------------
// AudioPullCallback
// Desc		: コールバック 
// Param	: ユーザーデータのポインタ  
//			: ストリームデータ 
//			: サイズ 
//--------------------------------------------------------------------------------------------------
static void AudioPullCallback(void *userdata, Uint8 *stream, int len)
{
	SDLAudio *self = static_cast<SDLAudio*>(userdata);

	// 無音で埋める 
	memset(stream, 0, len);

	ISoundBox *mixer = self->mixer();
	if (mixer) {
		//const s32 numSamples = len / (s32)sizeof(s16);
		const s32 numSamples = len / (s32)(sizeof(s16) * 2);
		mixer->read((s16*)stream, numSamples);
	}
#ifdef C62EMU_DEBUG
	static FILE *dump = fopen("pull_dump.raw", "wb");
	static int cbs = 0;
	if (dump && cbs < 215) {		// 1024フレーム×215回 ≒ 5秒
		fwrite(stream, 1, len, dump);
		if (++cbs == 215) { fclose(dump); dump = NULL; }
	}
#endif
}

//--------------------------------------------------------------------------------------------------
// SDLAudio
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLAudio::SDLAudio()
{
	mDevice = 0;
	mChannels = 0;

	// 破棄しちゃだめ 
	mMixer = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~SDLAudio
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SDLAudio::~SDLAudio()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 	 
// Param	: サンプリングレート  
//			: チャンネル数 
//			: プルコールバック 
//			: コールバックパラメータ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SDLAudio::init(s32 sampleRate, u32 channels)
{
	C62EMU_LOG_INFO("sdl2", "initializing SDL_AUDIO...");

	if (SDL_Init(SDL_INIT_AUDIO) != 0) {
		C62EMU_LOG_ERROR("sdl2", "SDL_Init audio failed.: %s", SDL_GetError());
		return (-1);
	}

	mChannels = (s32)channels;

	SDL_AudioSpec desired = {0};
	desired.freq = sampleRate;
	desired.format = AUDIO_S16;
	desired.channels = (Uint8)channels;
	desired.samples = 1024;	// とりあえず固定 
	desired.callback = AudioPullCallback;
	desired.userdata = this;

	SDL_AudioSpec obtained;
	mDevice = SDL_OpenAudioDevice(nullptr, 0, &desired, &obtained, 0);
	if (mDevice == 0) {
		C62EMU_LOG_ERROR("sdl2", "SDL_OpenAudioDevice failed.: %s", SDL_GetError());
		return (-1);
	}
	C62EMU_LOG_INFO("sdl2", "audio device open.");

	// オーディオ情報 
	C62EMU_LOG_INFO("sdl2", "AudioSpec");
	C62EMU_LOG_INFO("sdl2", "  Sample Rate: %d", obtained.freq);
	C62EMU_LOG_INFO("sdl2", "  Format	  : %s", GetFormatName(obtained.format));
	C62EMU_LOG_INFO("sdl2", "  Channels   : %d", obtained.channels);
	C62EMU_LOG_INFO("sdl2", "  Samples	  : %d", obtained.samples);

	SDL_PauseAudioDevice(mDevice, 0);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了 
// Param	: なし 
// Return	: なし  
//--------------------------------------------------------------------------------------------------
void SDLAudio::shutdown()
{
	if (mDevice) {
		SDL_PauseAudioDevice(mDevice, 1);
		SDL_CloseAudioDevice(mDevice);
		mDevice = 0;
		C62EMU_LOG_INFO("sdl2", "audio device closed.");
	}
	SDL_QuitSubSystem(SDL_INIT_AUDIO);
	C62EMU_LOG_INFO("sdl2", "SDL_AUDIO terminated.");
}
//--------------------------------------------------------------------------------------------------
// suspend
// Desc		: 中断 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLAudio::suspend()
{
	if (mDevice) {
		SDL_PauseAudioDevice(mDevice, 1);
	}
}
//--------------------------------------------------------------------------------------------------
// resume
// Desc		: 再開 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void SDLAudio::resume()
{
	if (mDevice) {
		SDL_PauseAudioDevice(mDevice, 0);
	}
}


}	// c62emu

