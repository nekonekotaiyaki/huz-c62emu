//--------------------------------------------------------------------------------------------------
// File		: fence.cpp
// Desc		: フェンス 
//--------------------------------------------------------------------------------------------------
#include "fence.h"
#include "common/logger.h"

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// Fence
// Desc		: コンストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Fence::Fence()
{
	mCmdQueue = nullptr;
	mFence = nullptr;
	mEvent = nullptr;
	mValue = 0;
}
//--------------------------------------------------------------------------------------------------
// ~Fence
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
Fence::~Fence()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: ID3D12CommandQueue*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Fence::init(ID3D12Device *dev, ID3D12CommandQueue *queue)
{
	// フェンス作成 
	HRESULT hr = dev->CreateFence(mValue, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&mFence));
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "failed to create fence.: 0x%x", hr);
		return (-1);
	}

	// イベント作成 
	mEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
	if (!mEvent) {
		C62EMU_LOG_ERROR("d3d12", "failed to create event.");
		return (-1);
	}

	mValue = 0;
	mCmdQueue = queue;
	mCmdQueue->AddRef();
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0
//--------------------------------------------------------------------------------------------------
s32 Fence::shutdown()
{
	if (mFence) {
		mFence->Release();
		mFence = nullptr;
	}
	if (mEvent) {
		CloseHandle(mEvent);
		mEvent = nullptr;
	}
	if (mCmdQueue) {
		mCmdQueue->Release();
		mCmdQueue = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// signal
// Desc		: GPUにシグナルを送る 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Fence::signal()
{
	if (!mCmdQueue) {
		C62EMU_LOG_WARN("d3d12", "fence has not been initialized.");
		return (-1);
	}
	mValue++;
	HRESULT hr = mCmdQueue->Signal(mFence, mValue);
	if (FAILED(hr)) {
		C62EMU_LOG_ERROR("d3d12", "failed to signal fence.: 0x%x", hr);
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// wait
// Desc		: GPUの終了待ち 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Fence::wait()
{
	if (!mCmdQueue) {
		C62EMU_LOG_WARN("d3d12", "fence has not been initialized.");
		return (-1);
	}
	if (mFence->GetCompletedValue() < mValue) {
		HRESULT hr = mFence->SetEventOnCompletion(mValue, mEvent);
		if (FAILED(hr)) {
			C62EMU_LOG_ERROR("d3d12", "failed to set event on completion.: 0x%x", hr);
			return (-1);
		}
		WaitForSingleObject(mEvent, INFINITE);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// syncGpu
// Desc		: GPUにシグナルを送って終了待ちする 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 Fence::syncGpu()
{
	if (signal() == 0) {
		return (wait());
	}
	return (-1);
}

//--------------------------------------------------------------------------------------------------
// isDone
// Desc		: 最後にsignal()した値まで、GPUが終わったか。待たない 
// Param	: なし 
// Return	: 真=終わった（またはsignalしていない）
//			: 偽=まだ 
//--------------------------------------------------------------------------------------------------
bool Fence::isDone()
{
	if (!mFence) {
		return (true);
	}
	return (mFence->GetCompletedValue() >= mValue);
}

}	// c62emu

