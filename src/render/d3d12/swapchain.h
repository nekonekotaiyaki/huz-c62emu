//--------------------------------------------------------------------------------------------------
// File		: swapchain.h
// Desc		: スワップチェーンラッパー 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_SWAPCHAIN_H__
#define	__C62EMU_SWAPCHAIN_H__

#include "common/types.h"
#include "gfxctx.h"
#include "fence.h"
#include "descriptorheap.h"
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>

namespace c62emu {

class SwapChain {
public:
	SwapChain(GraphicsContext *gfxContext);
	virtual ~SwapChain();
	s32 init(HWND hWnd, u32 w, u32 h, bool fullscreen, ID3D12Device *dev);
	s32 shutdown();
	s32 clearBack(float r, float g, float b);
	s32 drawBack(ID3D12Device *dev);

private:
	GraphicsContext	*mGfxContext;
	IDXGISwapChain3	*mSwapChain;
	ID3D12Resource	*mBuff[2];
	DescriptorHeap	*mRtvHeap;
	Fence			*mFence;
	u32	mFrameIndex;
	u32 mWidth;
	u32 mHeight;
};

}	// c62emu

#endif	// __C62EMU_SWAPCHAIN_H__
