//--------------------------------------------------------------------------------------------------
// File		: constantbuffer.h
// Desc		: 定数バッファ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_CONSTANT_BUFFER_H__
#define	__C62EMU_CONSTANT_BUFFER_H__

#include "common/types.h"
#include "gpubuffer.h"
#include "descriptorheap.h"
#include "transfer.h"
#include <d3d12.h>

namespace c62emu {

class ConstantBuffer {
public:
	ConstantBuffer(DescriptorContext *descriptorContext);
	virtual ~ConstantBuffer();
	s32 init(ID3D12Device *dev, u32 buffSize);
	s32 shutdown();
	s32 write(Transfer *taransfer, const void *data, u32 size);

	inline GpuBuffer *get() {
		return (mBuff);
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
	DescriptorContext	*mDescriptorContext;
	s32	mDHeapIndex;
	D3D12_CPU_DESCRIPTOR_HANDLE	mHandleCpu;
	D3D12_GPU_DESCRIPTOR_HANDLE	mHandleGpu;
};

}	// c62emu

#endif	// __C62EMU_CONSTANT_BUFFER_H__

