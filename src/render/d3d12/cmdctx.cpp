//--------------------------------------------------------------------------------------------------
// File		: cmdctx.h
// Desc		: コマンドコンテキスト  
//--------------------------------------------------------------------------------------------------
#include "cmdctx.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// CommandContext
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CommandContext::CommandContext(ResourceStateCache *resStateCache)
{
	// 破棄してはダメ 
	mResStateCache = resStateCache;

	// 破棄して良いメンバー 
	mAllocator = nullptr;
	mList = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~CommandContext
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
CommandContext::~CommandContext()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: コマンド関連の初期化 
// Param	: ID3D12Device*
//			: コマンドタイプ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::init(ID3D12Device *dev, D3D12_COMMAND_LIST_TYPE type)
{
	HRESULT hr;

	// アロケータ 
	hr = dev->CreateCommandAllocator(type, IID_PPV_ARGS(&mAllocator));
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "faild to create CommandAllocator.: 0x%x\n", hr);
		return (-1);
	}

	// コマンドリスト 
	hr = dev->CreateCommandList(0, type, mAllocator, nullptr, IID_PPV_ARGS(&mList));
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "faild to create CommandList.: 0x%x\n", hr);
		return (-1);
	}

	// 閉じておく 
	mList->Close();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0
//--------------------------------------------------------------------------------------------------
s32 CommandContext::shutdown()
{
	if (mList) {
		mList->Release();
		mList = nullptr;
	}
	if (mAllocator) {
		mAllocator->Release();
		mAllocator = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセットする 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::reset()
{
	if (mAllocator && mList) {
		mAllocator->Reset();
		mList->Reset(mAllocator, nullptr);
		return (0);
	}
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// finish
// Desc		: コマンドを閉じる 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::finish()
{
	if (mAllocator && mList) {
		mList->Close();
		return (0);
	}
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// setViewportAndSissor
// Desc		: ビューポートとシザーを設定する 
// Param	: 幅 
//			: 高さ 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::setViewportAndSissor(u32 w, u32 h)
{
	D3D12_VIEWPORT viewport = {};
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width	= (float)w;
	viewport.Height   = (float)h;
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	D3D12_RECT scissor = {};
	scissor.left   = 0;
	scissor.top	= 0;
	scissor.right  = w;
	scissor.bottom = h;

	mList->RSSetViewports(1, &viewport);
	mList->RSSetScissorRects(1, &scissor);	
	return (0);
}
//--------------------------------------------------------------------------------------------------
// setRenderTarget
// Desc		: デプスステンシルなしでOutput-Mergerにレンダーターゲットを設定する 
// Param	: DESCRIPTORの位置 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::setRenderTarget(D3D12_CPU_DESCRIPTOR_HANDLE handle)
{
	mCurrRTV = handle;
	mList->OMSetRenderTargets(1, &mCurrRTV, FALSE, nullptr);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// clearRenderTargetView
// Desc		: setRenderTargetで設定したレンダーターゲットをクリアする 
// Param	: r
//			: g
//			: b
//			: a
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::clearRenderTargetView(float r, float g, float b, float a)
{
	const float clearColor[] = {r, g, b, a};
	mList->ClearRenderTargetView(mCurrRTV, clearColor, 0, nullptr);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// resourceBarrier
// Desc		: リソースバリアを設定する 
// Param	: 対象のリソースのポインタ 
//			: 遷移先ステート 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::resourceBarrier(ID3D12Resource *res, D3D12_RESOURCE_STATES state)
{
	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	barrier.Transition.pResource = res;
	barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	barrier.Transition.StateBefore = mResStateCache->state(res);
	barrier.Transition.StateAfter = state;
	mList->ResourceBarrier(1, &barrier);

	// カレントを設定 
	mResStateCache->set(res, state);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// resourceBarrier
// Desc		: UAVバリアを設定する 
// Param	: 対象のリソースのポインタ 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 CommandContext::resourceBarrier(ID3D12Resource *res)
{
	D3D12_RESOURCE_BARRIER barrier = {};
	barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
	barrier.UAV.pResource = res;
	barrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	mList->ResourceBarrier(1, &barrier);
	return (0);
}

}	// c62emu

