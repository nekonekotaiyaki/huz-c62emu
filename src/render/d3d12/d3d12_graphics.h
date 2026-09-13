//--------------------------------------------------------------------------------------------------
// File		: d3d12_graphics.h
// Desc		: D3D12グラフィック 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_D3D12_GRAPHICS_H__
#define	__C62EMU_D3D12_GRAPHICS_H__

#include "common/types.h"
#include "interface/igraphics.h"
#include "gfxctx.h"
#include "swapchain.h"
#include "videoout.h"
#include <windows.h>
#include <d3d12.h>

#if defined(C62EMU_DEBUG)
#include "processmeter.h"
#endif

namespace c62emu {

class D3D12Graphics : public IGraphics {
public:
	D3D12Graphics();
	virtual ~D3D12Graphics();
	virtual s32 init(void *handle, s32 w, s32 h, bool fullscreen) override;
	virtual s32 shutdown() override;
	virtual s32 drawFrame(double delta) override;
	virtual s32 switchVideoOutSource(void *src) override;

	inline ID3D12Device *dev() {
		return (mDevice);
	}
	inline GraphicsContext *gfxContext() {
		return (mGfxContext);
	}

private:
	ID3D12Device		*mDevice;
	GraphicsContext		*mGfxContext;
	SwapChain			*mSwapChain;
	VideoOut			*mVideoOut;

#if defined(C62EMU_DEBUG)
	ID3D12Debug		*mDebugLayer;
	ProcessMeter	*mProcessMeter;
#endif
};

}	// c62emu

#endif	// __C62EMU_D3D12_GRAPHICS_H__

