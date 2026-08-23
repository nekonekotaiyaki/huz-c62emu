//--------------------------------------------------------------------------------------------------
// File		: texture2d.cpp
// Desc		: テクスチャ2D 
//--------------------------------------------------------------------------------------------------
#include "texture2d.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Texture2D
// Desc		: コンストラクタ 
// Param	: ディスクリプターヒープコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Texture2D::Texture2D(DescriptorContext *descriptorContext)
{
	// 絶対破棄しちゃだめ 
	mDescriptorContext = descriptorContext;

	mBuff = nullptr;
	mFormat = DXGI_FORMAT_UNKNOWN;
	mWidth = 0;
	mHeight = 0;
	for (s32 i = 0; i < 3; i++) {
		mDHeapIndex[i] = -1;
		mHandleCpu[i] = {};
		mHandleGpu[i] = {};
	}
}
//--------------------------------------------------------------------------------------------------
// ~Texture2D
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Texture2D::~Texture2D()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: フォーマット 
//			: 幅 
//			: 高さ 
//			: 初期ステート 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Texture2D::init(
	ID3D12Device *dev,
	DXGI_FORMAT format,
	u32 w,
	u32 h,
	D3D12_RESOURCE_STATES state)
{
	s32 result;
	ID3D12Resource *res;

	// テクスチャ設定 
	// ミップマップはしない。２Ｄだし 
	D3D12_RESOURCE_DESC desc = {};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	desc.Format = format;
	desc.Width = w;
	desc.Height = h;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS; // UAVにも使えるように 

	// バッファ作成 
	mBuff = new GpuBuffer();
	result = mBuff->init(dev, &desc, state);
	if (result < 0) {
		return (-1);
	}
	res = mBuff->resource();

	// SRVディスクリプタヒープを確保 
	mDHeapIndex[0] = mDescriptorContext->alloc(DESCRIPTOR_TYPE_SRV);
	if (mDHeapIndex[0] < 0) {
		return (-1);
	}
	// UAVディスクリプタヒープを確保 
	mDHeapIndex[1] = mDescriptorContext->alloc(DESCRIPTOR_TYPE_UAV);
	if (mDHeapIndex[1] < 0) {
		return (-1);
	}
	// サンプラーディスクリプターヒープを確保 
	mDHeapIndex[2] = mDescriptorContext->alloc(DESCRIPTOR_TYPE_SAMPLER);
	if (mDHeapIndex[2] < 0) {
		return (-1);
	}

	// SRV情報 
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = format;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.Texture2D.MipLevels = 1;

	// UAV情報   
	D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
	uavDesc.Format = format;
	uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;

	// サンプラ情報 
	D3D12_SAMPLER_DESC	sampler;
	sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
	sampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	sampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	sampler.MipLODBias = 0.0f;
	sampler.MaxAnisotropy = 1;
	sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
	sampler.BorderColor[0] = 0.0f;
	sampler.BorderColor[1] = 0.0f;
	sampler.BorderColor[2] = 0.0f;
	sampler.BorderColor[3] = 0.0f;
	sampler.MinLOD = 0.0f;
	sampler.MaxLOD = D3D12_FLOAT32_MAX;

	// SRV作成 
	mHandleCpu[0] = mDescriptorContext->getCpuHandle(DESCRIPTOR_TYPE_SRV, mDHeapIndex[0]);
	mHandleGpu[0] = mDescriptorContext->getGpuHandle(DESCRIPTOR_TYPE_SRV, mDHeapIndex[0]);
	dev->CreateShaderResourceView(res, &srvDesc, mHandleCpu[0]);

	// UAV作成 
	mHandleCpu[1] = mDescriptorContext->getCpuHandle(DESCRIPTOR_TYPE_UAV, mDHeapIndex[1]);
	mHandleGpu[1] = mDescriptorContext->getGpuHandle(DESCRIPTOR_TYPE_UAV, mDHeapIndex[1]);
	dev->CreateUnorderedAccessView(res, nullptr, &uavDesc, mHandleCpu[1]);

	// Sampler作成 
	mHandleCpu[2] = mDescriptorContext->getCpuHandle(DESCRIPTOR_TYPE_SAMPLER, mDHeapIndex[2]);
	mHandleGpu[2] = mDescriptorContext->getGpuHandle(DESCRIPTOR_TYPE_SAMPLER, mDHeapIndex[2]);
	dev->CreateSampler(&sampler, mHandleCpu[2]);

	// OK
	mFormat = format;
	mWidth = w;
	mHeight = h;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 Texture2D::shutdown()
{
	if (mDHeapIndex[0] >= 0) {
		mDescriptorContext->release(DESCRIPTOR_TYPE_SRV, mDHeapIndex[0]);
		mDHeapIndex[0] = -1;
	}
	if (mDHeapIndex[1] >= 0) {
		mDescriptorContext->release(DESCRIPTOR_TYPE_UAV, mDHeapIndex[1]);
		mDHeapIndex[1] = -1;
	}
	if (mDHeapIndex[2] >= 0) {
		mDescriptorContext->release(DESCRIPTOR_TYPE_SAMPLER, mDHeapIndex[2]);
		mDHeapIndex[2] = -1;
	}

	if (mBuff) {
		delete mBuff;
		mBuff = nullptr;
	}

	mFormat = DXGI_FORMAT_UNKNOWN;
	mWidth = 0;
	mHeight = 0;

	for (s32 i = 0; i < 3; i++) {
		mHandleCpu[i] = {};
		mHandleGpu[i] = {};
	}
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
s32 Texture2D::write(Transfer *transfer, const void *data, u32 size)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "texture2D is not initialized.");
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
s32 Texture2D::read(Transfer *transfer, void *data, u32 size)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "texture2D is not initialized.");
		return (-1);
	}

	// 読み込み  
	s32 result = transfer->readback(data, size, mBuff);
	return (result);
}

}	// c62emu

