//--------------------------------------------------------------------------------------------------
// File		: d3d12_graphics.h
// Desc		: DX12グラフィック 
//--------------------------------------------------------------------------------------------------
#include "d3d12_graphics.h"
#include "common/logger.h"
#include <windows.h>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// D3D12Graphics
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
D3D12Graphics::D3D12Graphics()
{
	mDevice = nullptr;
	mGfxContext = nullptr;
	mSwapChain = nullptr;
	mVideoOut = nullptr;

#if defined(C62EMU_DEBUG)
	mDebugLayer = nullptr;
	mProcessMeter = nullptr;
#endif
}
//--------------------------------------------------------------------------------------------------
// ~D3D12Graphics
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
D3D12Graphics::~D3D12Graphics()
{
	shutdown();
	C62EMU_LOG_INFO("d3d12", "D3D12 terminated.");
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ウィンドウハンドル 
//			: 描画領域の幅 
//			: 描画領域の高さ 
//			: フルスクリーンかどうか 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 D3D12Graphics::init(void *handle, s32 w, s32 h, bool fullscreen)
{
	C62EMU_LOG_INFO("d3d12", "initializing D3D12...");
	HRESULT hr;
	s32 result;

#if defined(C62EMU_DEBUG)
	// デバッグレイヤーを有効にする 
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&mDebugLayer)))) {
		mDebugLayer->EnableDebugLayer();
		/*
		ID3D12Debug1 *dbg1 = nullptr;
		if (SUCCEEDED(mDebugLayer->QueryInterface(IID_PPV_ARGS(&dbg1)))) {
			dbg1->SetEnableGPUBasedValidation(FALSE);
			dbg1->Release();
		}
		*/
	}
#endif

	// デバイス作成 
	{
		// ファクトリー 
		IDXGIFactory4 *factory;
		hr = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "faild to create DXGIFactory.: 0x%x\n", hr);
			return (-1);
		}

		// アダプタ 
		IDXGIAdapter1 *adapter;
		s32 index = 0;
		const s32 GB = 1024 * 1024;
		while (factory->EnumAdapters1(index++, &adapter) != DXGI_ERROR_NOT_FOUND) {
			DXGI_ADAPTER_DESC1 desc;
			adapter->GetDesc1(&desc);
	
			// ソフトウェアレンダラをスキップ
			if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
				continue;
			}
	
			// utf-16を変換 
			char name[128];
			WideCharToMultiByte(
				CP_UTF8, 0, desc.Description, -1, name, sizeof(name), nullptr, nullptr);
	
			// GPU情報のログ出力
			C62EMU_LOG_INFO("d3d12", "GPU [ %s ]", name);
			C62EMU_LOG_INFO("d3d12", "  Video  RAM: %d MB", desc.DedicatedVideoMemory / GB);
			C62EMU_LOG_INFO("d3d12", "  System RAM: %d MB", desc.DedicatedSystemMemory / GB);
			C62EMU_LOG_INFO("d3d12", "  Shared RAM: %d MB", desc.SharedSystemMemory / GB);
	
			// このアダプタを使ってデバイスを作成
			hr = D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&mDevice));
			adapter->Release();
			if (SUCCEEDED(hr)) {
				C62EMU_LOG_INFO("d3d12", "device created with adapter.");
				break;
			}
			else {
				C62EMU_LOG_WARN("d3d12", "failed to create device with adapter.: %x", hr);
				continue;
			}
		}

		// 破棄 
		factory->Release();

		// デバイスが作れなかった？ 
		if (!mDevice) {
			C62EMU_LOG_ERROR("d3d12", "failed to create D3D12 device with adapter.");
			return (-1);
		}
	}

	// グラフィックスコンテキスト 
	mGfxContext = new GraphicsContext();
	result = mGfxContext->init(mDevice);
	if (result < 0) {
		return (-1);
	}


	// スワップチェーン 
	mSwapChain = new SwapChain(mGfxContext);
	result = mSwapChain->init((HWND)handle, w, h, fullscreen, mDevice);
	if (result < 0) {
		return (-1);
	}

	// ビデオアウト 
	mVideoOut = new VideoOut(mGfxContext);
	result = mVideoOut->init(mDevice, w, h);
	if (result < 0) {
		return (-1);
	}

#if defined(C62EMU_DEBUG)

	ID3D12InfoQueue *iq = nullptr;
	if (SUCCEEDED(mDevice->QueryInterface(IID_PPV_ARGS(&iq)))) {
		iq->SetBreakOnSeverity(D3D12_MESSAGE_SEVERITY_ERROR, TRUE);
		iq->Release();
	}

	// プロセスメーター 
	mProcessMeter = new ProcessMeter(mGfxContext);
	result = mProcessMeter->init(mDevice, w, h);
	if (result < 0) {
		return (-1);
	}

#endif

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 D3D12Graphics::shutdown()
{
#if defined(C62EMU_DEBUG)
	if (mDebugLayer) {
		mDebugLayer->Release();
		mDebugLayer = nullptr;
	}
	if (mProcessMeter) {
		delete mProcessMeter;
		mProcessMeter = nullptr;
	}
#endif

	if (mVideoOut) {
		delete mVideoOut;
		mVideoOut = nullptr;
	}
	if (mSwapChain) {
		delete mSwapChain;
		mSwapChain = nullptr;
	}
	if (mGfxContext) {
		delete mGfxContext;
		mGfxContext = nullptr;
	}
	if (mDevice) {
		mDevice->Release();
		mDevice = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// drawFrame
// Desc		: フレーム描画 
// Param	: デルタタイム  
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 D3D12Graphics::drawFrame(double delta)
{
	// 画面クリア。描画コマンドはここでリセットされるので注意  
	mSwapChain->clearBack(0.5f, 0.5f, 0.5f);

	// ここでエミュレータの出力を描画 

	// ビデオアウト 
	if (mVideoOut) {
		mVideoOut->addDrawCommands();
	}

#if defined(C62EMU_DEBUG)
	mProcessMeter->addDrawCommands(delta);
#endif

	// 描画（同期付き）。描画コマンドはここでクローズされる  
	mSwapChain->drawBack(mDevice);
	return (0);
}
//--------------------------------------------------------------------------------------------------
// switchVideoOutSource
// Desc		: ビデオアウトソースを設定する 
// Param	: IGraphicsがVideoOutSourceを知らないため、void*で渡される 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 D3D12Graphics::switchVideoOutSource(void *src)
{
	s32 result = -1;
	if (mVideoOut) {
		result = mVideoOut->setCurrentVideoOut((VideoOutSource*)src);
	}
	return (result);
}

}	// c62emu 

