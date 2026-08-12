//-------------------------------------------------------------------------------------------------
// File		: descriptorheap.cpp
// Desc		: ディスクリプターヒープ 
//-------------------------------------------------------------------------------------------------
#include "descriptorheap.h"
#include "common/logger.h"

namespace c62emu {

//-------------------------------------------------------------------------------------------------
// DescriptorHeap
// Desc		: コンストラクタ 
// Param	: ディスクリプタヒープタイプ 
// Return	: なし 
//-------------------------------------------------------------------------------------------------
DescriptorHeap::DescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE type)
{
	mType = type;
	mHeap = nullptr;
	mDescriptorSize = 0;
	mNumDescriptors = 0;
}
//-------------------------------------------------------------------------------------------------
// ~DescriptorHeap
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//-------------------------------------------------------------------------------------------------
DescriptorHeap::~DescriptorHeap()
{
	shutdown();
}
//-------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: 数 
// Return	:  0=成功 
//			: -1=失敗 
//-------------------------------------------------------------------------------------------------
s32 DescriptorHeap::init(ID3D12Device *dev, u32 num)
{
	D3D12_DESCRIPTOR_HEAP_FLAGS flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
	if ((mType == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV) ||
		(mType == D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER)) {
		flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
	}

	// 設定 
	D3D12_DESCRIPTOR_HEAP_DESC desc = {};
	desc.Type = mType;
	desc.NumDescriptors = num;
	desc.Flags = flags;
	desc.NodeMask = 0;

	// 作成 
	HRESULT hr = dev->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&mHeap));
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "failed to create descriptor heap.: 0x%x", hr);
		return (-1);
	}

	// OK 
	mNumDescriptors = num;
	mDescriptorSize = dev->GetDescriptorHandleIncrementSize(mType);
	mUsageTable.resize(num, false);
	return (0);
}
//-------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//-------------------------------------------------------------------------------------------------
s32 DescriptorHeap::shutdown()
{
	if (mHeap) {
		mHeap->Release();
		mHeap = nullptr;
	}
	mDescriptorSize = 0;
	mNumDescriptors = 0;
	return (0);
}
//-------------------------------------------------------------------------------------------------
// alloc
// Desc		: ディスクリプタヒープ内に配置する 
// Param	: なし 
// Return	: インデックス=成功  
//			: -1=失敗 
//-------------------------------------------------------------------------------------------------
s32 DescriptorHeap::alloc()
{
	for (s32 index = 0; index < (s32)mNumDescriptors; index++) {
		if (!mUsageTable[index]) {
			mUsageTable[index] = true;
			return (index);
		}
	}
	C62EMU_LOG_WARN("d3d12", "descriptor heap count is full.");
	return (-1);
}
//-------------------------------------------------------------------------------------------------
// release
// Desc		: ディスクリプタヒープのインデックスを返却する 
// Param	: インデックス 
// Return	:  0=成功 
//			: -1=失敗 
//-------------------------------------------------------------------------------------------------
s32 DescriptorHeap::release(s32 index)
{
	if ((index >= 0) && (index < (s32)mNumDescriptors)) {
		mUsageTable[index] = false;
		return (0);
	}
	return (-1);
}
//-------------------------------------------------------------------------------------------------
// getCpuHandle
// Desc		: インデックス位置を指すCPUハンドルを返す 
// Param	: インデックス（デフォルトは先頭） 
// Return	: D3D12_CPU_DESCRIPTOR_HANDLE
//-------------------------------------------------------------------------------------------------
D3D12_CPU_DESCRIPTOR_HANDLE DescriptorHeap::getCpuHandle(s32 index=0)
{
	D3D12_CPU_DESCRIPTOR_HANDLE top = mHeap->GetCPUDescriptorHandleForHeapStart();
	if ((index < 0) || (index >= mNumDescriptors)) {
		C62EMU_LOG_WARN("d3d12", "descriptor heap index is overflow or underflow: %d", index);
		return (top);
	}
	top.ptr = (top.ptr + (index * mDescriptorSize));
	return (top);
}
//-------------------------------------------------------------------------------------------------
// getGpuHandle
// Desc		: インデックス位置を指すGPUハンドルを返す 
// Param	: インデックス（デフォルトは先頭） 
// Return	: D3D12_GPU_DESCRIPTOR_HANDLE
//-------------------------------------------------------------------------------------------------
D3D12_GPU_DESCRIPTOR_HANDLE DescriptorHeap::getGpuHandle(s32 index=0)
{
	D3D12_GPU_DESCRIPTOR_HANDLE top = mHeap->GetGPUDescriptorHandleForHeapStart();
	if ((index < 0) || (index >= mNumDescriptors)) {
		C62EMU_LOG_WARN("d3d12", "descriptor heap index is overflow or underflow: %d", index);
		return (top);
	}
	top.ptr = (top.ptr + (index * mDescriptorSize));
	return (top);
}


//-------------------------------------------------------------------------------------------------
// 管理クラス 
//-------------------------------------------------------------------------------------------------
// DescriptorContext
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//-------------------------------------------------------------------------------------------------
DescriptorContext::DescriptorContext()
{
	for (s32 i = 0; i < 4; i++) {
		mDescriptorHeap[i] = nullptr;
	}
}
//-------------------------------------------------------------------------------------------------
// ~DescriptorContext
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//-------------------------------------------------------------------------------------------------
DescriptorContext::~DescriptorContext()
{
	shutdown();
}
//-------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//-------------------------------------------------------------------------------------------------
s32 DescriptorContext::init(ID3D12Device *dev)
{
	D3D12_DESCRIPTOR_HEAP_TYPE types[] = {
		D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
		D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER,
		D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
		D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
	};
	for (s32 i = 0; i < 4; i++) {
		mDescriptorHeap[i] = new DescriptorHeap(types[i]);
		if (mDescriptorHeap[i]->init(dev, DESCRIPTOR_MAX) < 0) {
			return (-1);
		}
	}
	return (0);
}
//-------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//-------------------------------------------------------------------------------------------------
s32 DescriptorContext::shutdown()
{
	for (s32 i = 0; i < 4; i++) {
		if (mDescriptorHeap[i]) {
			delete mDescriptorHeap[i];
			mDescriptorHeap[i] = nullptr;
		}
	}
	return (0);
}

}	// c62emu

