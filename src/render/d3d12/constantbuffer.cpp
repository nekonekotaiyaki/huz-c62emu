//--------------------------------------------------------------------------------------------------
// File		: constantbuffer.cpp
// Desc		: 定数バッファ 
//--------------------------------------------------------------------------------------------------
#include "constantbuffer.h"
#include "common/align.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// ConstantBuffer
// Desc		: コンストラクタ 
// Param	: ディスクリプターヒープコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ConstantBuffer::ConstantBuffer(DescriptorContext *descriptorContext)
{
	mDescriptorContext = descriptorContext;
	mBuff = nullptr;
	mDHeapIndex = -1;
	mHandleCpu = {};
	mHandleGpu = {};
}
//--------------------------------------------------------------------------------------------------
// ~ConstantBuffer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ConstantBuffer::~ConstantBuffer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: バッファサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ConstantBuffer::init(ID3D12Device *dev, u32 buffSize)
{
	// 256byteアラインメント 
	buffSize = C62EMU_ALIGN_256(buffSize);

	// 生成情報 
	D3D12_RESOURCE_DESC desc = {};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;	
	desc.Width = buffSize;
	desc.Height = 1;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	desc.Flags = D3D12_RESOURCE_FLAG_NONE;

	// 作成 
	mBuff = new GpuBuffer();
	if (mBuff->init(dev, &desc, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER) < 0) {
		return (-1);
	}

	// ディスクリプタヒープを確保 
	mDHeapIndex = mDescriptorContext->alloc(DESCRIPTOR_TYPE_CBV);
	if (mDHeapIndex < 0) {
		return (-1);
	}

	// 定数バッファビュー情報   
	ID3D12Resource *res = mBuff->resource();
	D3D12_CONSTANT_BUFFER_VIEW_DESC view = {};
	view.BufferLocation = res->GetGPUVirtualAddress();
	view.SizeInBytes = buffSize;

	// 定数バッファビュー作成    
	mHandleCpu = mDescriptorContext->getCpuHandle(DESCRIPTOR_TYPE_CBV, mDHeapIndex);
	mHandleGpu = mDescriptorContext->getGpuHandle(DESCRIPTOR_TYPE_CBV, mDHeapIndex);
	dev->CreateConstantBufferView(&view, mHandleCpu);

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 ConstantBuffer::shutdown()
{
	if (mDHeapIndex >= 0) {
		mDescriptorContext->release(DESCRIPTOR_TYPE_CBV, mDHeapIndex);
		mDHeapIndex = -1;
	}
	if (mBuff) {
		delete mBuff;
		mBuff = nullptr;
	}
	mHandleCpu = {};
	mHandleGpu = {};
	return (0);
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: 書き込み 
// Param	: 転送コントローラ 
//			: データ 
//			: データサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ConstantBuffer::write(Transfer *transfer, const void *data, u32 size)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "constant buffer is not initialized.");
		return (-1);
	}

	// 書き込み 
	s32 result = transfer->upload(mBuff, data, size);
	return (result);
}

}	// c62emu

