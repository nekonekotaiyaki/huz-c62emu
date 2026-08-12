//--------------------------------------------------------------------------------------------------
// File		: swapchain.cpp
// Desc		: スワップチェーンラッパー 
//--------------------------------------------------------------------------------------------------
#include "swapchain.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// SwapChain
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SwapChain::SwapChain(GraphicsContext *gfxContext)
{
	// 絶低破棄しちゃだめ 
	mGfxContext = gfxContext;

	// 破棄して良いメンバー 
	mSwapChain = nullptr;
	mBuff[0] = nullptr;
	mBuff[1] = nullptr;
	mRtvHeap = nullptr;
	mFence = nullptr;

	// その他 
	mFrameIndex = 0;
}
//--------------------------------------------------------------------------------------------------
// ~SwapChain
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
SwapChain::~SwapChain()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ウィンドウハンドル 
//			: 描画領域の幅 
//			: 描画領域の高さ 
//			: フルスクリーンかどうか 
//			: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SwapChain::init(HWND hWnd, u32 w, u32 h, bool fullscreen, ID3D12Device *dev)
{
	HRESULT hr;

	// スワップチェーンを生成 
	{
		// ファクトリー 
		IDXGIFactory4 *factory;
		hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "faild to create DXGIFactory.: 0x%x\n", hr);
			return (-1);
		}

		// スワップチェーン作成 
		IDXGISwapChain *sc = nullptr;
		DXGI_SWAP_CHAIN_DESC scDesc = {};
		scDesc.BufferCount = 2;
		scDesc.BufferDesc.Width = w;
		scDesc.BufferDesc.Height = h;
		scDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
		scDesc.OutputWindow = hWnd;
		scDesc.SampleDesc.Count = 1;
		scDesc.Windowed = !fullscreen;
		hr = factory->CreateSwapChain(mGfxContext->drawCmdQueue(), &scDesc, &sc);
		factory->Release();
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "faild to create swap chain.: 0x%x\n", hr);
			return (-1);
		}

		// 3へ上げる 
		hr = sc->QueryInterface(IID_PPV_ARGS(&mSwapChain));
		sc->Release();
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "faild to query from swapchain1 to swapchain3.: %x\n", hr);
			return (-1);
		}

		// フレームインデックス 
		mFrameIndex = mSwapChain->GetCurrentBackBufferIndex();

		// 幅と高さ 
		mWidth = w;
		mHeight = h;
	}

	// RTV用のディスクリプタヒープを作成する 
	mRtvHeap = new DescriptorHeap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	if (mRtvHeap->init(dev, 2) < 0) {
		return (-1);
	}

	// リソースを取得する 
	for (s32 i = 0; i < 2; i++) {

		// バッファを取り出す 
		hr = mSwapChain->GetBuffer(i, IID_PPV_ARGS(&mBuff[i]));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "faild to get swapchain buffer[%d].: 0x%x\n", i, hr);
			return (-1);
		}

		// 作る場所を設定 
		D3D12_CPU_DESCRIPTOR_HANDLE handle = mRtvHeap->getCpuHandle(i);
		dev->CreateRenderTargetView(mBuff[i], nullptr, handle);
	}

	// フェンス 
	mFence = new Fence();
	s32 result = mFence->init(dev, mGfxContext->drawCmdQueue());
	if (result < 0) {
		return (-1);
	}

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 削除する 
// Param	: なし 
// Return	: 常に0
//--------------------------------------------------------------------------------------------------
s32 SwapChain::shutdown()
{
	if (mFence) {
		delete mFence;
		mFence = nullptr;
	}

	for (s32 i = 0; i < 2; i++) {
		if (mBuff[i]) {
			mBuff[i]->Release();
			mBuff[i] = nullptr;
		}
	}
	if (mRtvHeap) {
		delete mRtvHeap;
		mRtvHeap = nullptr;
	}
	if (mSwapChain) {
		mSwapChain->Release();
		mSwapChain = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// clearBack
// Desc		: バックバッファをクリア 
// Param	: r
//			: g
//			: b
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SwapChain::clearBack(float r, float g, float b)
{
	CommandContext *drawCmd = mGfxContext->drawCommand();
	ID3D12Resource *backBuff = mBuff[mFrameIndex];
	D3D12_CPU_DESCRIPTOR_HANDLE handle = mRtvHeap->getCpuHandle(mFrameIndex);

	// リセット 
	drawCmd->reset();

	// バックバッファのRTVのバリアを設定 
	if (!drawCmd->hasResource(backBuff)) {
		drawCmd->initResourceState(backBuff, D3D12_RESOURCE_STATE_PRESENT);
	}

	// 書き込み状態へ 
	drawCmd->resourceBarrier(backBuff, D3D12_RESOURCE_STATE_RENDER_TARGET);

	// ビューポートとシザーを設定 
	drawCmd->setViewportAndSissor(mWidth, mHeight);

	// 画面クリア 
	drawCmd->setRenderTarget(handle);
	drawCmd->clearRenderTargetView(r, g, b, 1.0f);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// drawBack
// Desc		: バックバッファに書き込む 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 SwapChain::drawBack(ID3D12Device *dev)
{
	CommandContext *drawCmd = mGfxContext->drawCommand();
	ID3D12Resource *backBuff = mBuff[mFrameIndex];

	// 表示状態へ 
	drawCmd->resourceBarrier(backBuff, D3D12_RESOURCE_STATE_PRESENT);

	// コマンド閉じ 
	drawCmd->finish();

	// コマンド実行 
	ID3D12CommandList *cmdLists[] = {drawCmd->list()};
	ID3D12CommandQueue *queue = mGfxContext->drawCmdQueue();
	queue->ExecuteCommandLists(1, cmdLists);

	// 表示切り替え 
	HRESULT hr = mSwapChain->Present(1, 0);
	if (FAILED(hr)) {
		C62EMU_LOG_WARN("d3d12", "failed to present.: 0x%x", hr);
		if (hr == DXGI_ERROR_DEVICE_REMOVED) {
			hr = dev->GetDeviceRemovedReason();
			C62EMU_LOG_WARN("d3d12", "device removed reason: %x", hr);
			return (-1);
		}
	}
	mFrameIndex ^= 1;

	// 終了待ち 
	mFence->syncGpu();

	return (0);
}

}	// c62emu

