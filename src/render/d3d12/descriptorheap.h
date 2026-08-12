//-------------------------------------------------------------------------------------------------
// File		: descriptorheap.h
// Desc		: ディスクリプターヒープ 
//-------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_DESCRIPTOR_HEAP_H__
#define	__C62EMU_DESCRIPTOR_HEAP_H__

#include "common/types.h"
#include <d3d12.h>
#include <vector>

#define	DESCRIPTOR_MAX			(128)
#define	DESCRIPTOR_TYPE_CBV		(0)	// CBV/SRV/UAVは同じヒープ 
#define	DESCRIPTOR_TYPE_SRV		(0)	// CBV/SRV/UAVは同じヒープ 
#define	DESCRIPTOR_TYPE_UAV		(0)	// CBV/SRV/UAVは同じヒープ 
#define	DESCRIPTOR_TYPE_SAMPLER	(1)
#define	DESCRIPTOR_TYPE_RTV		(2)
#define	DESCRIPTOR_TYPE_DSV		(3)
#define	DESCRIPTOR_TYPE_CBV_SRV_UAV	(0)

namespace c62emu {

class DescriptorHeap {
public:
	DescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE type);
	virtual ~DescriptorHeap();
	s32 init(ID3D12Device *dev, u32 num);
	s32 shutdown();
	s32 alloc();
	s32 release(s32 index);
	D3D12_CPU_DESCRIPTOR_HANDLE getCpuHandle(s32 index);
	D3D12_GPU_DESCRIPTOR_HANDLE getGpuHandle(s32 index);
	inline u32 size() {
		return (mDescriptorSize);
	}
	inline u32 count() {
		return (mNumDescriptors);
	}
	inline ID3D12DescriptorHeap *get() {
		return (mHeap);
	}
	inline D3D12_DESCRIPTOR_HEAP_TYPE type() {
		return (mType);
	}


private:
	ID3D12DescriptorHeap		*mHeap;
	D3D12_DESCRIPTOR_HEAP_TYPE	mType;
	std::vector<bool>			mUsageTable;
	u32							mDescriptorSize;
	u32							mNumDescriptors;
};

// 管理クラス 
class DescriptorContext {
public:
	DescriptorContext();
	virtual ~DescriptorContext();
	s32 init(ID3D12Device *dev);
	s32 shutdown();

	inline s32 alloc(s32 type) {
		return (mDescriptorHeap[type]->alloc());
	}
	inline s32 release(s32 type, s32 index) {
		return (mDescriptorHeap[type]->release(index));
	}
	inline D3D12_CPU_DESCRIPTOR_HANDLE getCpuHandle(s32 type, s32 index) {
		return (mDescriptorHeap[type]->getCpuHandle(index));
	}
	inline D3D12_GPU_DESCRIPTOR_HANDLE getGpuHandle(s32 type, s32 index) {
		return (mDescriptorHeap[type]->getGpuHandle(index));
	}
	inline u32 size(s32 type) {
		return (mDescriptorHeap[type]->size());
	}
	inline u32 count(s32 type) {
		return (mDescriptorHeap[type]->count());
	}
	inline ID3D12DescriptorHeap *heap(s32 type) {
		return (mDescriptorHeap[type]->get());
	}


private:
	DescriptorHeap	*mDescriptorHeap[4];
};

}	// c62emu

#endif	// __C62EMU_DESCRIPTOR_HEAP_H__
