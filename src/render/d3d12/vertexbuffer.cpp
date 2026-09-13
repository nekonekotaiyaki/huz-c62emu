//--------------------------------------------------------------------------------------------------
// File		: vertexbuffer.cpp
// Desc		: 頂点バッファ 
//--------------------------------------------------------------------------------------------------
#include "vertexbuffer.h"
#include "common/align.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// VertexBuffer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VertexBuffer::VertexBuffer()
{
	mBuff = nullptr;
	mBytesPerVertex = 0;
	mNumVertices = 0;
	mView.BufferLocation = 0;
	mView.StrideInBytes = 0;
	mView.SizeInBytes = 0;
}
//--------------------------------------------------------------------------------------------------
// ~VertexBuffer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VertexBuffer::~VertexBuffer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: 頂点あたりのバイト数 
//			: 頂点数 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VertexBuffer::init(ID3D12Device *dev, u32 stride, u32 numVertices)
{
	// 16byteアラインメント 
	u32 buffSize = C62EMU_ALIGN_16(stride * numVertices);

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

	// 頂点バッファビュー 
	ID3D12Resource *res = mBuff->resource();
	mView.BufferLocation = res->GetGPUVirtualAddress();
	mView.StrideInBytes = stride;
	mView.SizeInBytes = buffSize;

	// OK
	mBytesPerVertex = stride;
	mNumVertices = numVertices;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 VertexBuffer::shutdown()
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
s32 VertexBuffer::write(Transfer *transfer, const void *vertices)
{
	if (!mBuff) {
		C62EMU_LOG_ERROR("d3d12", "vertex buffer is not initialized.");
		return (-1);
	}

	// 書き込み 
	u32 size = mNumVertices * mBytesPerVertex;
	s32 result = transfer->upload(mBuff, vertices, size);
	return (result);
}

}	// c62emu

