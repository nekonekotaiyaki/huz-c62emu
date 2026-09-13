//--------------------------------------------------------------------------------------------------
// File		: videoout.cpp
// Desc		: ビデオアウト四角形 
//--------------------------------------------------------------------------------------------------
#include "videoout.h"
#include "videoout_sandstorm.h"
#include "common/logger.h"
#include "common/math/mtx44.h"
#include "shader/d3d12_shader_generated.h"

/*
// シェーダー 
extern unsigned char gVideoOutVsh[];
extern unsigned char gVideoOutPsh[];
extern unsigned int gVideoOutVshSize;
extern unsigned int gVideoOutPshSize;

// ビデオアウト用砂嵐シェーダー 
extern unsigned char gSandStormCsh[];
extern unsigned int gSandStormCshSize;
*/

#define	SIG_FLAG	(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT)


namespace c62emu {

//--------------------------------------------------------------------------------------------------
// VideoOut
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VideoOut::VideoOut(GraphicsContext *gfxContext)
{
	// 絶低破棄しちゃだめ 
	mGfxContext = gfxContext;

	// 消してもいいメンバ 
	mRootSignature = nullptr;
	mPipelineState = nullptr;
	mVertexBuff = nullptr;
	mConstantBuff[0] = nullptr;
	mConstantBuff[1] = nullptr;
	mNoise = nullptr;

	// その他 
	mCurrentVideoOut = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~VideoOut
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
VideoOut::~VideoOut()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: 幅 
//			: 高さ 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoOut::init(ID3D12Device *dev, u32 w, u32 h)
{
	D3D12_INPUT_ELEMENT_DESC inputElementDescs[] = {
		{
			"POSITION",
			0,
			DXGI_FORMAT_R32G32B32_FLOAT,
			0,
			0,
			D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			0
		},
		{
			"TEXCOORD",
			0,
			DXGI_FORMAT_R32G32_FLOAT,
			0,
			12,
			D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
			0
		},
	};
	s32 result;

	// RootSignatureを作る 
	mRootSignature = new RootSignature();
	mRootSignature->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 0, 2, 0);		// b0,b1
	mRootSignature->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, 0);		// t0
	result = mRootSignature->build(dev, SIG_FLAG);
	if (result < 0) {
		return (-1);
	}

	// PipelineState
	// BLENDはONE,ZEROのADD 
	// RASTERIZERはソリッド、時計回り 
	// DEPTH_STENCILは使わない  
	mPipelineState = new PipelineState();
	mPipelineState->setRootSignature(mRootSignature->get());
	mPipelineState->setVS(gVideoOutVsh, gVideoOutVshSize);
	mPipelineState->setPS(gVideoOutPsh, gVideoOutPshSize);
	mPipelineState->setInputLayout(inputElementDescs, 2);
	mPipelineState->setPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
	mPipelineState->setRTVFormat(DXGI_FORMAT_R8G8B8A8_UNORM);
	mPipelineState->setCullMode(D3D12_CULL_MODE_NONE);
	result = mPipelineState->build(dev);
	if (result < 0) {
		return (-1);
	}

	// 頂点データ 
	{
		struct VERTEX {
			float	pos[3];
			float	uv[2];
		};

		// バッファ作成 
		mVertexBuff = new VertexBuffer();
		result = mVertexBuff->init(dev, sizeof(VERTEX), 4);
		if (result < 0) {
			return (-1);
		}

		/*
		 * 0 -- 1
		 * |    |
		 * 2 -- 3
		 */
		VERTEX vertices[] = {
			{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f}},	// 0
			{{1.0f, 0.0f, 0.0f}, {1.0f, 0.0f}},	// 1
			{{0.0f,-1.0f, 0.0f}, {0.0f, 1.0f}},	// 2
			{{1.0f,-1.0f, 0.0f}, {1.0f, 1.0f}},	// 3
		};
		result = mVertexBuff->write(mGfxContext->transfer(), vertices);
		if (result < 0) {
			return (-1);
		}
	}

	// 定数バッファ 
	{
		struct VSINFO {
			MTX44 WorldMtx;
			MTX44 ViewProjMtx;
		};
		struct PSINFO {
			u32 TexImageSize[4];
		};
		const u32 size[] = {sizeof(VSINFO), sizeof(PSINFO)};
		VSINFO vsInfo;
		PSINFO psInfo;

		// イメージサイズ 
		psInfo.TexImageSize[0] = 0;
		psInfo.TexImageSize[1] = 0;
		psInfo.TexImageSize[2] = 0;
		psInfo.TexImageSize[3] = 0;
		
		// 生成 
		for (s32 i = 0; i < 2; i++) {
			mConstantBuff[i] = new ConstantBuffer(mGfxContext->descriptorContext());
			result = mConstantBuff[i]->init(dev, size[i]); 
			if (result < 0) {
				return (-1);
			}
		}

		// ワールド行列作成 
		float x = -1.0f;	// 左上 右に動かすときは+(offsetX / width)
		float y =  1.0f;	// 左上 下に動かすときは-(offsetY / height)
		MTX44_Scaling(vsInfo.WorldMtx, (float)w, (float)h, 1.0f);
		vsInfo.WorldMtx[3][0] = x;
		vsInfo.WorldMtx[3][1] = y;

		// 射影行列作成 
		MTX44_Ortho(vsInfo.ViewProjMtx, (float)w, (float)h, 0.0f, 1.0f);
		MTX44_Transpose(vsInfo.ViewProjMtx, vsInfo.ViewProjMtx);

		// b0転送 
		result = mConstantBuff[0]->write(mGfxContext->transfer(), &vsInfo, size[0]);
		if (result < 0) {
			return (-1);
		}

		// b1転送 
		result = mConstantBuff[1]->write(mGfxContext->transfer(), &psInfo, size[1]);
		if (result < 0) {
			return (-1);
		}
	}

	// デフォルトビデオアウト 
	{
		VideoOutSandStorm *sandstorm = new VideoOutSandStorm(mGfxContext);
		result = sandstorm->init(dev);
		if (result < 0) {
			C62EMU_LOG_ERROR("d3d12", "failed to initialize default videoout.");
			delete sandstorm;
			return (-1);
		}
		mNoise = sandstorm;

		// カレントに設定する 
		setCurrentVideoOut(mNoise);
	}

	C62EMU_LOG_INFO("d3d12", "set default video out...");
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 VideoOut::shutdown()
{
	if (mNoise) {
		delete mNoise;
		mNoise = nullptr;
	}
	for (s32 i = 0; i < 2; i++) {
		if (mConstantBuff[i]) {
			delete mConstantBuff[i];
			mConstantBuff[i] = nullptr;
		}
	}
	if (mVertexBuff) {
		delete mVertexBuff;
		mVertexBuff = nullptr;
	}
	if (mPipelineState) {
		delete mPipelineState;
		mPipelineState = nullptr;
	}
	if (mRootSignature) {
		delete mRootSignature;
		mRootSignature = nullptr;
	}
	mCurrentVideoOut = nullptr;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// addDrawCommands 
// Desc		: コマンドリストにコマンドを追加する 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoOut::addDrawCommands()
{
	// 設定されていない場合は無視 
	if (!mCurrentVideoOut) {
		C62EMU_LOG_WARN("d3d12", "videoout is null!");
		return (-1);
	}

	// テクスチャがnullの場合も無視  
	Texture2D *tex = mCurrentVideoOut->texture();
	if (!tex) {
		C62EMU_LOG_WARN("d3d12", "videoout has null texture!");
		return (-1);
	}

	// ビデオアウトを呼び出しておく 
	mCurrentVideoOut->dispatch();

	// リソースを取り出す 
	GpuBuffer *texBuff = tex->get();
	CommandContext	*drawCmd = mGfxContext->drawCommand();
	ID3D12Resource *res = texBuff->resource();

	// テクスチャをSRVにする 
	if (!drawCmd->hasResource(res)) {
		drawCmd->initResourceState(res, texBuff->state());
	}

	// UAV→SRVのときNON_PIXEL_SHADER_RESOURCEが必要？ 
	D3D12_RESOURCE_STATES states = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE
								 | D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	drawCmd->resourceBarrier(res, states);

	// ディスクリプタヒープ 
	DescriptorContext *descriptorContext = mGfxContext->descriptorContext();
	ID3D12DescriptorHeap *heaps[] = {
		descriptorContext->heap(DESCRIPTOR_TYPE_CBV_SRV_UAV),
	};

	// コマンド 	
	ID3D12GraphicsCommandList *list = drawCmd->list();
	list->SetGraphicsRootSignature(mRootSignature->get());
	list->SetPipelineState(mPipelineState->get());
	list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	list->IASetVertexBuffers(0, 1, mVertexBuff->view());
	list->SetDescriptorHeaps(1, heaps);
	list->SetGraphicsRootDescriptorTable(0, mConstantBuff[0]->handleGpu());	// CBV
	list->SetGraphicsRootDescriptorTable(1, tex->handleGpu(0));				// SRV
	list->DrawInstanced(mVertexBuff->numVertices(), 1, 0, 0);

	// テクスチャを戻す（UAVに戻す） 
	drawCmd->resourceBarrier(res, texBuff->state());

	return (0);
}
//--------------------------------------------------------------------------------------------------
// setCurrentVideoOut
// Desc		: ビデオアウトを切り替える 
// Param	: 対象のビデオアウト 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoOut::setCurrentVideoOut(VideoOutSource *src)
{
	if (!src) {
		C62EMU_LOG_INFO("d3d12", "setCurrentVideoOut: src is noise!");
		return (setCurrentVideoOut(mNoise));
	}

	s32 result = UpdateTexInfo(src);
	if (result < 0) {
		C62EMU_LOG_ERROR("d3d12", "failed to update tex info.");
		return (-1);
	}
	mCurrentVideoOut = src;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// UpdateTexInfo
// Desc		: srcのテクスチャサイズに合わせてPSINFOを更新する 
// Param	: VideoOutSource*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 VideoOut::UpdateTexInfo(VideoOutSource *src)
{
	Texture2D *tex = src->texture();
	if (!tex) {
		C62EMU_LOG_WARN("d3d12", "UpdateTexInfo: src has null texture!");
		return (-1);
	}

	// イメージサイズ 
	struct PSINFO {
		u32 TexImageSize[4];
	} psInfo;
	psInfo.TexImageSize[0] = tex->width();
	psInfo.TexImageSize[1] = tex->height();
	psInfo.TexImageSize[2] = 0;
	psInfo.TexImageSize[3] = 0;

	// b1転送 
	s32 result = mConstantBuff[1]->write(mGfxContext->transfer(), &psInfo, sizeof(PSINFO));
	return (result);
}

}	// c62emu

