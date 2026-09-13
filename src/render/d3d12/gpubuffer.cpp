//--------------------------------------------------------------------------------------------------
// File		: gpubuffer.cpp
// Desc		: GPU用のバッファ 
//--------------------------------------------------------------------------------------------------
#include "gpubuffer.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// GpuBuffer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
GpuBuffer::GpuBuffer()
{
	mRes = nullptr;
	mState = D3D12_RESOURCE_STATE_COMMON;
}
//--------------------------------------------------------------------------------------------------
// ~GpuBuffer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
GpuBuffer::~GpuBuffer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: GPU用のバッファを生成する 
// Param	: ID3D12Device*
//			: 生成情報 
//			: 初期リソースステート 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 GpuBuffer::init(ID3D12Device *dev, D3D12_RESOURCE_DESC *desc, D3D12_RESOURCE_STATES state)
{
	// プロパティ 
	D3D12_HEAP_PROPERTIES prop = {};
	prop.Type = D3D12_HEAP_TYPE_DEFAULT;

	// 作成 
	HRESULT hr = dev->CreateCommittedResource(
		&prop,
		D3D12_HEAP_FLAG_NONE,
		desc,
		D3D12_RESOURCE_STATE_COMMON,
		nullptr,
		IID_PPV_ARGS(&mRes));

	// 失敗 
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "GpuBuffer: failed to create committed resource.: 0x%x", hr);
		return (-1);
	}

	// 初期ステートを覚えておく。戻り先になる 
	mState = state;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 削除 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 GpuBuffer::shutdown()
{
	if (mRes) {
		mRes->Release();
		mRes = nullptr;
	}
	mState = D3D12_RESOURCE_STATE_COMMON;
	return (0);
}

}	// c62emu

