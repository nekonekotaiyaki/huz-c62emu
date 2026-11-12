//--------------------------------------------------------------------------------------------------
// File		: computebuffer.cpp
// Desc		: コンピュートで使うバッファ 
//--------------------------------------------------------------------------------------------------
#include "computebuffer.h"
#include "common/logger.h"

namespace c62emu {

namespace {

	inline u32 GetFormatSize(DXGI_FORMAT format) {
		switch (format) {
		case DXGI_FORMAT_R8_UINT:
		case DXGI_FORMAT_R8_UNORM:
			return (1);
		case DXGI_FORMAT_R16_UINT:
			return (2);
		case DXGI_FORMAT_R32_UINT:
		case DXGI_FORMAT_R32_SINT:
		case DXGI_FORMAT_R32_FLOAT:
		case DXGI_FORMAT_R8G8B8A8_UNORM:
			return (4);
		case DXGI_FORMAT_R32G32_UINT:
			return (8);
		case DXGI_FORMAT_R32G32B32A32_UINT:
			return (16);
		default:
			return (0);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// ComputeBuffer
// Desc		: コンストラクタ 
// Param	: ディスクリプターヒープコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ComputeBuffer::ComputeBuffer(DescriptorContext *descriptorContext)
{
	// 絶対破棄しちゃだめ 
	mDescriptorContext = descriptorContext;

	mBuff = nullptr;
	mFormat = DXGI_FORMAT_UNKNOWN;
	mViewType = VIEW_TYPE_TYPED_UAV;
	mNumElements = 0;
	mElementStride = 0;
	mDHeapIndex = -1;
	mHandleCpu = {};
	mHandleGpu = {};
}
//--------------------------------------------------------------------------------------------------
// ~ComputeBuffer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ComputeBuffer::~ComputeBuffer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: フォーマット 
//			: ビュータイプ  
//			: 要素数  
//			: 要素辺のサイズ  
//			: 初期ステート 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ComputeBuffer::init(
	ID3D12Device *dev,
	DXGI_FORMAT format,
	VIEW_TYPE viewType,
	u32 count,
	u32 stride,
	D3D12_RESOURCE_STATES state)
{
	s32 result;
	ID3D12Resource *res;

	// リソース設定 
	D3D12_RESOURCE_DESC desc = {};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	desc.Format = DXGI_FORMAT_UNKNOWN;	// unknownで作っておく 
	desc.Width = (u64)count * stride;
	desc.Height = 1;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS; // UAVにも使えるように 

	// バッファ作成 
	mBuff = new GpuBuffer();
	result = mBuff->init(dev, &desc, state);
	if (result < 0) {
		return (-1);
	}
	res = mBuff->resource();

	// ディスクリプタヒープ 
	if (viewType == VIEW_TYPE_TYPED_UAV) {

		// UAVディスクリプタヒープを確保 
		mDHeapIndex = mDescriptorContext->alloc(DESCRIPTOR_TYPE_UAV);
		if (mDHeapIndex < 0) {
			return (-1);
		}

		// サイズ 
		u32 formatSize = GetFormatSize(format);
		if (formatSize == 0) {
			C62EMU_LOG_ERROR("d3d12", "ComputeBuffer: unsupported format for typed UAV.");
			return (-1);
		}

		// UAV情報   
		D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
		uavDesc.Format = format;
		uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
		uavDesc.Buffer.NumElements = (u32)(((u64)count * stride) / formatSize);

		// UAV作成 
		mHandleCpu = mDescriptorContext->getCpuHandle(DESCRIPTOR_TYPE_UAV, mDHeapIndex);
		mHandleGpu = mDescriptorContext->getGpuHandle(DESCRIPTOR_TYPE_UAV, mDHeapIndex);
		dev->CreateUnorderedAccessView(res, nullptr, &uavDesc, mHandleCpu);
	}
	else {

		// SRVディスクリプタヒープを確保 
		mDHeapIndex = mDescriptorContext->alloc(DESCRIPTOR_TYPE_SRV);
		if (mDHeapIndex < 0) {
			return (-1);
		}

		// SRV情報 
		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
		srvDesc.Format = DXGI_FORMAT_UNKNOWN;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srvDesc.Buffer.NumElements = count;
		srvDesc.Buffer.StructureByteStride = stride;

		// SRV作成 
		mHandleCpu = mDescriptorContext->getCpuHandle(DESCRIPTOR_TYPE_SRV, mDHeapIndex);
		mHandleGpu = mDescriptorContext->getGpuHandle(DESCRIPTOR_TYPE_SRV, mDHeapIndex);
		dev->CreateShaderResourceView(res, &srvDesc, mHandleCpu);
	}

	// OK
	mFormat = format;
	mViewType = viewType;
	mNumElements = count;
	mElementStride = stride;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 ComputeBuffer::shutdown()
{
	if (mDHeapIndex >= 0) {
		if (mViewType == VIEW_TYPE_TYPED_UAV) {
			mDescriptorContext->release(DESCRIPTOR_TYPE_UAV, mDHeapIndex);
		}
		else {
			mDescriptorContext->release(DESCRIPTOR_TYPE_SRV, mDHeapIndex);
		}
		mDHeapIndex = -1;
	}

	if (mBuff) {
		delete mBuff;
		mBuff = nullptr;
	}

	mFormat = DXGI_FORMAT_UNKNOWN;
	mNumElements = 0;
	mElementStride = 0;
	mHandleCpu = {};
	mHandleGpu = {};
	return (0);
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: 書き込み 
// Param	: 転送コントローラ 
//			: データ 
//			: サイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ComputeBuffer::write(Transfer *transfer, const void *data, u32 size)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "compute buffer is not initialized.");
		return (-1);
	}

	// 書き込み 
	s32 result = transfer->upload(mBuff, data, size);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// read
// Desc		: 読み込み 
// Param	: 転送コントローラ 
//			: 読み込み先 
//			: サイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ComputeBuffer::read(Transfer *transfer, void *data, u32 size)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "compute buffer is not initialized.");
		return (-1);
	}

	// 読み込み  
	s32 result = transfer->readback(data, size, mBuff);
	return (result);
}

}	// c62emu

