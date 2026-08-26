//--------------------------------------------------------------------------------------------------
// File		: videoout.h
// Desc		: ビデオアウト四角形 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VIDEOOUT_H__
#define	__C62EMU_VIDEOOUT_H__

#include "common/types.h"
#include "gfxctx.h"
#include "rootsignature.h"
#include "pipelinestate.h"
#include "vertexbuffer.h"
#include "constantbuffer.h"
#include "videoout_source.h"
#include <d3d12.h>

namespace c62emu {

class VideoOut {
public:
	VideoOut(GraphicsContext *gfxContext);
	virtual ~VideoOut();
	s32 init(ID3D12Device *dev, u32 w, u32 h);
	s32 shutdown();
	s32 addDrawCommands();
	s32 setCurrentVideoOut(VideoOutSource *src);
			
private:
	s32 UpdateTexInfo(VideoOutSource *src);

	GraphicsContext	*mGfxContext;
	RootSignature	*mRootSignature;
	PipelineState	*mPipelineState;
	VertexBuffer	*mVertexBuff;
	ConstantBuffer	*mConstantBuff[2];
	VideoOutSource	*mNoise;
	VideoOutSource	*mCurrentVideoOut;
};

}	// c62emu

#endif	// __C62EMU_VIDEOOUT_H__
