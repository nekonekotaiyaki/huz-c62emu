//--------------------------------------------------------------------------------------------------
// File		: icdaudio.h
// Desc		: CD-DA 出力 インターフェース（CD ドライブ → SOUNDBOX ライン入力）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_ICDAUDIO_H__
#define	__C62EMU_ICDAUDIO_H__

#include "common/types.h"

namespace c62emu {

class ICdAudioOut {
public:
	ICdAudioOut() { }
	virtual ~ICdAudioOut() { }

	// 44.1kHz、s16 ステレオ(L,R,L,R...)を frames フレーム渡す 
	virtual void writeCdAudio(const s16 *stereo, u32 frames) = 0;
};

}	// c62emu

#endif	// __C62EMU_ICDAUDIO_H__
