//--------------------------------------------------------------------------------------------------
// File		: texture2d.h
// Desc		: テクスチャ2D 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_TEXTURE_2D__
#define	__C62EMU_TEXTURE_2D__

#include "common/types.h"
#include "gpubuffer.h"
#include "descriptorheap.h"
#include "transfer.h"
#include <d3d12.h>
#include <dxgi1_6.h>

namespace c62emu {

class Texture2D {
public:
	Texture2D(DescriptorContext *descriptorContext);
	virtual ~Texture2D();
	s32 init(
		ID3D12Device *dev,
		DXGI_FORMAT format,
		u32 w,
		u32 h,
		D3D12_RESOURCE_STATES state);
	s32 shutdown();
	s32 write(Transfer *transfer, const void *data, u32 size);
	s32 read(Transfer *transfer, void *data, u32 size);

	inline GpuBuffer *get() {
		return (mBuff);
	}
	inline u32 width() {
		return (mWidth);
	}
	inline u32 height() {
		return (mHeight);
	}
	inline DXGI_FORMAT format() {
		return (mFormat);
	}

	inline D3D12_CPU_DESCRIPTOR_HANDLE handleCpu(s32 type) {
		return (mHandleCpu[type]);
	}
	inline D3D12_GPU_DESCRIPTOR_HANDLE handleGpu(s32 type) {
		return (mHandleGpu[type]);
	}
	inline D3D12_GPU_VIRTUAL_ADDRESS gpuAddr() {
		return (mBuff->resource()->GetGPUVirtualAddress());
	}

private:
	GpuBuffer	*mBuff;
	DXGI_FORMAT	mFormat;
	u32	mWidth;
	u32	mHeight;
	DescriptorContext	*mDescriptorContext;
	s32	mDHeapIndex[3];
	D3D12_CPU_DESCRIPTOR_HANDLE	mHandleCpu[3];
	D3D12_GPU_DESCRIPTOR_HANDLE	mHandleGpu[3];
};

}	// c62emu

#endif	// __C62EMU_TEXTURE_2D__

