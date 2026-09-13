//--------------------------------------------------------------------------------------------------
// File		: indexbuffer.cpp
// Desc		: インデックスバッファ 
//--------------------------------------------------------------------------------------------------
#include "indexbuffer.h"
#include "common/align.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// IndexBuffer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
IndexBuffer::IndexBuffer()
{
	mBuff = nullptr;
	mNumFaces = 0;
	mView.BufferLocation = 0;
	mView.SizeInBytes = 0;
	mView.Format = DXGI_FORMAT_UNKNOWN;
}
//--------------------------------------------------------------------------------------------------
// ~IndexBuffer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
IndexBuffer::~IndexBuffer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: フォーマット 
//			: 面の数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 IndexBuffer::init(ID3D12Device *dev, DXGI_FORMAT format, u32 numFaces)
{

	// フォーマットチェックとバッファサイズ 
	if (format == DXGI_FORMAT_R16_UINT) {
		mStride = 2;
	}
	else if (format == DXGI_FORMAT_R32_UINT) {
		mStride = 4;
	}
	else {
		C62EMU_LOG_ERROR("d3d12", "illegal buffer format for index.");
		return (-1);
	}

	// 16byteアライン 
	u32 buffSize = C62EMU_ALIGN_16(mStride * numFaces * 3);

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
	if (mBuff->init(dev, &desc, D3D12_RESOURCE_STATE_INDEX_BUFFER) < 0) {
		return (-1);
	}

	// インデックスバッファビュー 
	ID3D12Resource *res = mBuff->resource();
	mView.BufferLocation = res->GetGPUVirtualAddress();
	mView.SizeInBytes = buffSize;
	mView.Format = format;

	// OK
	mNumFaces = numFaces;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 IndexBuffer::shutdown()
{
	if (mBuff) {
		delete mBuff;
		mBuff = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// write
// Desc		: 書き込み 
// Param	: 転送コントローラ 
//			: データ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 IndexBuffer::write(Transfer *transfer, const void *indices)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "index buffer is not initialized.");
		return (-1);
	}

	// 書き込み 
	u32 size = mStride * mNumFaces * 3;
	s32 result = transfer->upload(mBuff, indices, size);
	return (result);
}

}	// c62emu

