//--------------------------------------------------------------------------------------------------
// File		: gfxctx.h
// Desc		: グラフィックスコンテキスト 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_GRAPHICS_CONTEXT_H__
#define	__C62EMU_GRAPHICS_CONTEXT_H__

#include "common/types.h"
#include "descriptorheap.h"
#include "transfer.h"
#include "resstatecache.h"
#include <d3d12.h>

namespace c62emu {

class GraphicsContext {
public:
	GraphicsContext();
	virtual ~GraphicsContext();
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	inline ID3D12CommandQueue *drawCmdQueue() {
		return (mDrawCmdQueue);
	}
	inline ID3D12CommandQueue *computeCmdQueue() {
		return (mComputeCmdQueue);
	}
	inline CommandContext *drawCommand() {
		return (mDrawCmd);
	}
	inline CommandContext *computeCommand() {
		return (mComputeCmd);
	}
	inline Transfer *transfer() {
		return (mTransfer);
	}
	inline DescriptorContext *descriptorContext() {
		return (mDescriptorContext);
	}

private:
	ID3D12CommandQueue	*mDrawCmdQueue;
	ID3D12CommandQueue	*mComputeCmdQueue;
	CommandContext		*mDrawCmd;
	CommandContext		*mComputeCmd;
	Transfer			*mTransfer;
	DescriptorContext	*mDescriptorContext;
	ResourceStateCache	*mResStateCache;
};

}	// c62emu

#endif	// __C62EMU_GRAPHICS_CONTEXT_H__
