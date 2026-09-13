//--------------------------------------------------------------------------------------------------
// File		: videoout_sandstorm.cpp
// Desc		: 砂嵐ノイズのビデオアウトソース 
//--------------------------------------------------------------------------------------------------
#include "videoout_sandstorm.h"
#include "common/logger.h"
#include "shader/d3d12_shader_generated.h"

// テクスチャサイズ 
#define	TEX_W	(256)
#define	TEX_H	(256)

namespace c62emu {


//--------------------------------------------------------------------------------------------------
// VideoOutSandStorm
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VideoOutSandStorm::VideoOutSandStorm(GraphicsContext *gfxContext)
{
	mGfxContext = gfxContext;	// 破棄してはならない 
	mCompute = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~VideoOutSandStorm
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VideoOutSandStorm::~VideoOutSandStorm()
{
	shutdown();
}
	
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化処理 
// Param	: ID3D12Device*
// Reteurn	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoOutSandStorm::init(ID3D12Device *dev)
{
	// SandStormはnumthread(8,8,1)で作られている 
	ComputeVideoOut::INIT_PARAM initParam = {
		TEX_W,
		TEX_H,
		(TEX_W + 7) >> 3,
		(TEX_H + 7) >> 3,
		1
	};

	mCompute = new ComputeVideoOut(mGfxContext);
	s32 result = mCompute->init(dev, gSandStormCsh, gSandStormCshSize, &initParam);
	if (result < 0) {
		C62EMU_LOG_ERROR("d3d12", "failed to initialize VideoOutSandStorm.");
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 VideoOutSandStorm::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	return (0);
}

//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: ディスパッチ 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoOutSandStorm::dispatch()
{
	if (mCompute) {
		return (mCompute->dispatch());
	}
	C62EMU_LOG_WARN("d3d12", "VideoOutSandStorm::dispatch(): not initialized.");
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// texture
// Desc		: 出力テクスチャを取得する 
// Param	: なし 
// Return	: Texurte2D* 
//--------------------------------------------------------------------------------------------------
Texture2D *VideoOutSandStorm::texture()
{
	if (mCompute) {
		return (mCompute->texture());
	}
	C62EMU_LOG_WARN("d3d12", "VideoOutSandStorm::texture(): not initialized.");
	return (nullptr);
}

}	// c62emu

