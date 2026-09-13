//--------------------------------------------------------------------------------------------------
// File		: processmeter.h
// Desc		: プロセスメーター 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_PROCESS_METER_H__
#define	__C62EMU_PROCESS_METER_H__

#include "common/types.h"
#include "gfxctx.h"
#include "rootsignature.h"
#include "pipelinestate.h"
#include "vertexbuffer.h"
#include "constantbuffer.h"
#include <d3d12.h>

namespace c62emu {

class ProcessMeter {
public:
	ProcessMeter(GraphicsContext *gfxContext);
	virtual ~ProcessMeter();
	s32 init(ID3D12Device *dev, u32 w, u32 h);
	s32 shutdown();
	s32 addDrawCommands(double delta);

private:
	GraphicsContext	*mGfxContext;
	RootSignature	*mRootSignature;
	PipelineState	*mPipelineState;
	VertexBuffer	*mVertexBuff;
	ConstantBuffer	*mConstantBuff[3];
	u32	mWidth;
	u32	mHeight;
};

}	// c62emu

#endif	// __C62EMU_PROCESS_METER_H__

