//--------------------------------------------------------------------------------------------------
// File		: computebuffer.h
// Desc		: コンピュートで使うバッファ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_COMPUTE_BUFFER__
#define	__C62EMU_COMPUTE_BUFFER__

#include "common/types.h"
#include "gpubuffer.h"
#include "descriptorheap.h"
#include "transfer.h"
#include <d3d12.h>
#include <dxgi1_6.h>

namespace c62emu {

class ComputeBuffer {
public:
	enum VIEW_TYPE {
		VIEW_TYPE_TYPED_UAV,
		VIEW_TYPE_STRUCTURED_SRV,
	};

	ComputeBuffer(DescriptorContext *descriptorContext);
	virtual ~ComputeBuffer();
	s32 init(
		ID3D12Device *dev,
		DXGI_FORMAT format,
		VIEW_TYPE viewType,
		u32 count,
		u32 stride,
		D3D12_RESOURCE_STATES state);
	s32 shutdown();
	s32 write(Transfer *transfer, const void *data, u32 size);
	s32 read(Transfer *transfer, void *data, u32 size);

	inline GpuBuffer *get() {
		return (mBuff);
	}
	inline DXGI_FORMAT format() {
		return (mFormat);
	}
	inline VIEW_TYPE type() {
		return (mViewType);
	}
	inline u32 count() {
		return (mNumElements);
	}
	inline u32 stride() {
		return (mElementStride);
	}

	inline D3D12_CPU_DESCRIPTOR_HANDLE handleCpu() {
		return (mHandleCpu);
	}
	inline D3D12_GPU_DESCRIPTOR_HANDLE handleGpu() {
		return (mHandleGpu);
	}
	inline D3D12_GPU_VIRTUAL_ADDRESS gpuAddr() {
		return (mBuff->resource()->GetGPUVirtualAddress());
	}

private:
	GpuBuffer	*mBuff;
	DXGI_FORMAT	mFormat;
	VIEW_TYPE	mViewType;
	u32	mNumElements;
	u32	mElementStride;
	DescriptorContext	*mDescriptorContext;
	s32	mDHeapIndex;
	D3D12_CPU_DESCRIPTOR_HANDLE	mHandleCpu;
	D3D12_GPU_DESCRIPTOR_HANDLE	mHandleGpu;
};

}	// c62emu

#endif	// __C62EMU_COMPUTE_BUFFER__

