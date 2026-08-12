//--------------------------------------------------------------------------------------------------
// File		: gfxctx.cpp
// Desc		: グラフィックスコンテキスト 
//--------------------------------------------------------------------------------------------------
#include "gfxctx.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// GraphicsContext
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
GraphicsContext::GraphicsContext()
{
	mDrawCmdQueue = nullptr;
	mComputeCmdQueue = nullptr;
	mDrawCmd = nullptr;
	mComputeCmd = nullptr;
	mTransfer = nullptr;
	mDescriptorContext = nullptr;
	mResStateCache = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~GraphicsContext
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
GraphicsContext::~GraphicsContext()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 GraphicsContext::init(ID3D12Device *dev)
{
	s32 result;

	// リソースステートキャッシュ作成 
	mResStateCache = new ResourceStateCache();

	// コマンドキュー 
	{
		HRESULT hr;

		D3D12_COMMAND_QUEUE_DESC desc = {};
		desc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;

		// グラフィックス 
		desc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
		hr = dev->CreateCommandQueue(&desc, IID_PPV_ARGS(&mDrawCmdQueue));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "faild to create graphics command queue.: 0x%x\n", hr);
			return (-1);
		}

		// コンピュート 
		desc.Type = D3D12_COMMAND_LIST_TYPE_COMPUTE;
		hr = dev->CreateCommandQueue(&desc, IID_PPV_ARGS(&mComputeCmdQueue));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3D12", "faild to create computed command queue.: 0x%x\n", hr);
			return (-1);
		}
	}

	// 描画コマンドリストを作成 
	mDrawCmd = new CommandContext(mResStateCache);
	result = mDrawCmd->init(dev, D3D12_COMMAND_LIST_TYPE_DIRECT);
	if (result < 0) {
		return (-1);
	}

	// 計算用コマンドリストを作成 
	mComputeCmd = new CommandContext(mResStateCache);
	result = mComputeCmd->init(dev, D3D12_COMMAND_LIST_TYPE_COMPUTE);
	if (result < 0) {
		return (-1);
	}

	// 転送用コントローラを作成 
	mTransfer = new Transfer();
	result = mTransfer->init(dev, mDrawCmdQueue, mResStateCache);
	if (result < 0) {
		return (-1);
	}

	// ディスクリプタヒープコンテキスト作成 
	mDescriptorContext = new DescriptorContext();
	result = mDescriptorContext->init(dev);
	if (result < 0) {
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 GraphicsContext::shutdown()
{
	if (mDrawCmdQueue) {
		mDrawCmdQueue->Release();
		mDrawCmdQueue = nullptr;
	}
	if (mComputeCmdQueue) {
		mComputeCmdQueue->Release();
		mComputeCmdQueue = nullptr;
	}

	if (mDrawCmd) {
		delete mDrawCmd;
		mDrawCmd = nullptr;
	}
	if (mComputeCmd) {
		delete mComputeCmd;
		mComputeCmd = nullptr;
	}
	if (mTransfer) {
		delete mTransfer;
		mTransfer = nullptr;
	}
	if (mDescriptorContext) {
		delete mDescriptorContext;
		mDescriptorContext = nullptr;
	}
	if (mResStateCache) {
		delete mResStateCache;
		mResStateCache = nullptr;
	}

	return (0);
}

}	// c62emu

