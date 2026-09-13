//--------------------------------------------------------------------------------------------------
// File		: transfer.cpp
// Desc		: 転送コントローラ 
//--------------------------------------------------------------------------------------------------
#include "transfer.h"
#include "common/logger.h"
#include "common/align.h"
#include <string.h>

// バッファサイズ 
#define	BUFF_SIZE		(512 * 512 * 4)	// 1MB

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Transfer
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Transfer::Transfer()
{
	mUploadBuff = nullptr;
	mReadbackBuff = nullptr;
	mCmdQueue = nullptr;
	mCmdContext = nullptr;
	mFence = nullptr;
	mSize = 0;
}
//--------------------------------------------------------------------------------------------------
// ~Transfer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Transfer::~Transfer()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: ID3D12CommandQueue*（AddRefされる） 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Transfer::init(ID3D12Device *dev, ID3D12CommandQueue *queue, ResourceStateCache *resStateCache)
{
	// コマンドリスト作成 
	mCmdContext = new CommandContext(resStateCache);
	if (mCmdContext->init(dev, D3D12_COMMAND_LIST_TYPE_DIRECT) < 0) {
		return (-1);
	}

	// フェンス作成 
	mFence = new Fence();
	if (mFence->init(dev, queue)) {
		return (-1);
	}

	// バッファ生成 
	const u32 size = C62EMU_ALIGN_4(BUFF_SIZE);
	mUploadBuff = CreateBuffer(
		dev, D3D12_HEAP_TYPE_UPLOAD, D3D12_RESOURCE_STATE_GENERIC_READ, size);
	mReadbackBuff = CreateBuffer(
		dev, D3D12_HEAP_TYPE_READBACK, D3D12_RESOURCE_STATE_COPY_DEST, size);

	// エラー？ 
	if (!mUploadBuff || !mReadbackBuff) {
		return (-1);
	}

	// キューを取っておく 
	mCmdQueue = queue;
	mCmdQueue->AddRef();

	// サイズを取っておく 
	mSize = size;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 Transfer::shutdown()
{
	if (mCmdContext) {
		delete mCmdContext;
		mCmdContext = nullptr;
	}
	if (mFence) {
		delete mFence;
		mFence = nullptr;
	}
	if (mUploadBuff) {
		mUploadBuff->Release();
		mUploadBuff = nullptr;
	}
	if (mReadbackBuff) {
		mReadbackBuff->Release();
		mReadbackBuff = nullptr;
	}
	if (mCmdQueue) {
		mCmdQueue->Release();
		mCmdQueue = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// upload
// Desc		: GPUにデータをアップロードする 
// Param	: 書き込み先リソース 
//			: 書き込み元アドレス  
//			: 書き込みサイズ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Transfer::upload(GpuBuffer *dest, const void *src, u32 srcSize)
{
	// 未初期化 
	if (!mUploadBuff) {
		C62EMU_LOG_ERROR("d3d12", "upload buffer has not been created yet.");
		return (-1);
	}

	// リセット 
	mCmdContext->reset();

	// アップロードバッファに書き込み 
	{
		void *mapped = nullptr;

		// マップ 
		HRESULT hr = mUploadBuff->Map(0, nullptr, &mapped);
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "failed to map upload buffer.: 0x%x", hr);
			return (-1);
		}
		memcpy(mapped, src, srcSize);

		// アンマップ 
		D3D12_RANGE range = {0, srcSize};
		mUploadBuff->Unmap(0, &range);
	}

	// 転送先のステートの登録  
	ID3D12Resource *destRes = dest->resource();
	if (!mCmdContext->hasResource(destRes)) {
		mCmdContext->initResourceState(destRes, dest->initialState());
		mCmdContext->resourceBarrier(destRes, dest->state());
	}

	// コピー 
	mCmdContext->resourceBarrier(destRes, D3D12_RESOURCE_STATE_COPY_DEST);
	{
		ID3D12GraphicsCommandList *cmd = mCmdContext->list();
		cmd->CopyBufferRegion(destRes, 0, mUploadBuff, 0, srcSize);
	}
	mCmdContext->resourceBarrier(destRes, dest->state());

	// 閉じ 
	mCmdContext->finish();

	// 転送 
	ID3D12CommandList *cmdLists[] = {mCmdContext->list()};
	mCmdQueue->ExecuteCommandLists(1, cmdLists);

	// 転送待ち  
	mFence->syncGpu();

	return (0);
}
//--------------------------------------------------------------------------------------------------
// readback
// Desc		: GPUからデータを書き戻す 
// Param	: 書き込み先アドレス  
//			: データサイズ 
//			: 読み込み先リソース  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Transfer::readback(void *dest, u32 destSize, GpuBuffer *src)
{
	// 未初期化 
	if (!mReadbackBuff) {
		C62EMU_LOG_ERROR("d3d12", "readback buffer has not been created yet.");
		return (-1);
	}

	// リセット 
	mCmdContext->reset();

	// 転送元のステートの登録  
	ID3D12Resource *srcRes = src->resource();
	if (!mCmdContext->hasResource(srcRes)) {
		mCmdContext->initResourceState(srcRes, src->state());
	}

	// GPUから読み込む 
	mCmdContext->resourceBarrier(srcRes, D3D12_RESOURCE_STATE_COPY_SOURCE);
	{
		ID3D12GraphicsCommandList *cmd = mCmdContext->list();
		cmd->CopyBufferRegion(mReadbackBuff, 0, srcRes, 0, destSize);
	}
	mCmdContext->resourceBarrier(srcRes, src->state());

	// 閉じ 
	mCmdContext->finish();

	// 転送 
	ID3D12CommandList *cmdLists[] = {mCmdContext->list()};
	mCmdQueue->ExecuteCommandLists(1, cmdLists);

	// 転送待ち  
	mFence->syncGpu();

	// リードバックバッファを読み込み  
	{
		D3D12_RANGE range = {0, destSize};
		void *mapped = nullptr;

		// マップ 
		HRESULT hr = mReadbackBuff->Map(0, &range, &mapped);
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "failed to map readback buffer.: 0x%x", hr);
			return (-1);
		}

		// サイズチェックしてコピー  
		u32 size = (u32)(range.End - range.Begin);
		if (size < destSize) {
			C62EMU_LOG_ERROR("d3d12", "invalid readback size: %d/%d", size, destSize);
			return (-1);
		}
		memcpy(dest, mapped, destSize);

		// アンマップ 
		mReadbackBuff->Unmap(0, nullptr);
	}

	return (0);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// CreateBuffer
// Desc		: バッファ作成 
// Param	: ID3D12Device*
//			: ヒープタイプ 
//			: 初期リソースステート
//			: バッファサイズ  
// Return	: ID3D12Resurce*
//--------------------------------------------------------------------------------------------------
ID3D12Resource *Transfer::CreateBuffer(
	ID3D12Device *dev, D3D12_HEAP_TYPE type, D3D12_RESOURCE_STATES state, u32 size)
{
	// プロパティ 
	D3D12_HEAP_PROPERTIES prop = {};
	prop.Type = type;

	// 情報  
	D3D12_RESOURCE_DESC desc = {};
	desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	desc.Width = size;
	desc.Height = 1;
	desc.DepthOrArraySize = 1;
	desc.MipLevels = 1;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	desc.Flags = D3D12_RESOURCE_FLAG_NONE;

	// 作成 
	ID3D12Resource *res = nullptr;
	HRESULT hr = dev->CreateCommittedResource(
		&prop,
		D3D12_HEAP_FLAG_NONE,
		&desc,
		state,
		nullptr,
		IID_PPV_ARGS(&res));

	// 失敗 
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "Transfer: failed to create committed resource.: 0x%x", hr);
		return (nullptr);
	}
	return (res);
}

}	// c62emu

