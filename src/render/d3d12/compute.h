//--------------------------------------------------------------------------------------------------
// File		: compute.h
// Desc		: コンピュートシェーダーオブジェクト基底クラス 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_COMPUTE_H__
#define	__C62EMU_COMPUTE_H__

#include "common/types.h"
#include "gfxctx.h"
#include "fence.h"
#include "rootsignature.h"
#include <d3d12.h>

namespace c62emu {

class Compute {
public:
	Compute(GraphicsContext *gfxContext);
	virtual ~Compute();
	virtual s32 init(ID3D12Device *dev, const u8 *cs, u32 csSize, void *param) = 0;
	virtual s32 dispatch() = 0;
	virtual s32 shutdown();

protected:
	s32 CreatePipelineState(ID3D12Device *dev, const u8 *cs, const u32 size);
	void ReleasePipelineState();

	GraphicsContext		*mGfxContext;
	Fence				*mFence;
	RootSignature		*mRootSignature;
	ID3D12PipelineState	*mPipelineState;
	ID3D12CommandQueue	*mCmdQueue;
};

}	// c62emu

#endif	// __C62EMU_COMPUTE_H__

