//--------------------------------------------------------------------------------------------------
// File		: processmeter.cpp
// Desc		: プロセスメーター 
//--------------------------------------------------------------------------------------------------
#include "processmeter.h"
#include "shader/d3d12_shader_generated.h"
#include "common/logger.h"
#include "common/math/mtx44.h"
#include "common/math/vec3.h"
#include <stdio.h>
#include <algorithm>

/*
// シェーダー 
extern unsigned char gProcessMeterVsh[];
extern unsigned char gProcessMeterPsh[];
extern unsigned int gProcessMeterVshSize;
extern unsigned int gProcessMeterPshSize;
*/

#define	SIG_FLAG	(D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT)

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// ProcessMeter
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト  
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ProcessMeter::ProcessMeter(GraphicsContext *gfxContext)
{
	// 絶低破棄しちゃだめ 
	mGfxContext = gfxContext;

	// 消していいメンバ 
	mRootSignature = nullptr;
	mPipelineState = nullptr;
	mVertexBuff = nullptr;
	for (s32 i = 0; i < 3; i++) {
		mConstantBuff[i] = nullptr;
	}
	mWidth = 0;
	mHeight = 0;
}
//--------------------------------------------------------------------------------------------------
// ProcessMeter
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
ProcessMeter::~ProcessMeter()
{
	shutdown();
}
//--------------------------------------------------------------------------------------------------
// init
// Desc		: 初期化 
// Param	: ID3D12Device*
//			: 画面幅 
//			: 画面高さ 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ProcessMeter::init(ID3D12Device *dev, u32 w, u32 h)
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
		}
	};
	s32 result;

	// RootSignatureを作る 
	mRootSignature = new RootSignature();
	mRootSignature->addCBV(0, 0);	// b0
	mRootSignature->addCBV(1, 0);	// b1
	mRootSignature->addCBV(2, 0);	// b2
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
	mPipelineState->setVS(gProcessMeterVsh, gProcessMeterVshSize);
	mPipelineState->setPS(gProcessMeterPsh, gProcessMeterPshSize);
	mPipelineState->setInputLayout(inputElementDescs, 1);
	mPipelineState->setPrimitiveTopology(D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE);
	mPipelineState->setRTVFormat(DXGI_FORMAT_R8G8B8A8_UNORM);
	mPipelineState->setCullMode(D3D12_CULL_MODE_NONE);
	result = mPipelineState->build(dev);
	if (result < 0) {
		return (-1);
	}

	// 頂点データ 
	{
		// バッファ作成 
		mVertexBuff = new VertexBuffer();
		result = mVertexBuff->init(dev, sizeof(VEC3), 4);
		if (result < 0) {
			return (-1);
		}

		VEC3 vertices[] = {
			{0.0f, 0.0f, 0.0f},
			{1.0f, 0.0f, 0.0f},
			{0.0f,-1.0f, 0.0f},
			{1.0f,-1.0f, 0.0f}
		};
		result = mVertexBuff->write(mGfxContext->transfer(), vertices);
		if (result < 0) {
			return (-1);
		}
	}

	// 定数バッファ 
	{
		u32 sizeTable[] = {
			sizeof(float) * 16,
			sizeof(float) * 16,
			sizeof(float) * 4
		};

		// 生成 
		for (s32 i = 0; i < 3; i++) {
			mConstantBuff[i] = new ConstantBuffer(mGfxContext->descriptorContext());
			result = mConstantBuff[i]->init(dev, sizeTable[i]); 
			if (result < 0) {
				return (-1);
			}
		}

		// b0
		MTX44 projMtx;
		MTX44_Ortho(projMtx, (float)w, (float)h, 0.0f, 1.0f);
		//MTX44_OrthoOffCenter(projMtx, 0.0f, (float)w, (float)h, 0.0f, 0.0f, 1.0f);
		MTX44_Transpose(projMtx, projMtx);
		result = mConstantBuff[0]->write(mGfxContext->transfer(), projMtx, sizeTable[0]);
		if (result < 0) {
			return (-1);
		}

		// b2
		float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
		result = mConstantBuff[2]->write(mGfxContext->transfer(), color, sizeTable[2]);
		if (result < 0) {
			return (-1);
		}
	}
	mWidth = w;
	mHeight = h;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 破棄 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 ProcessMeter::shutdown()
{
	if (mRootSignature) {
		delete mRootSignature;
		mRootSignature = nullptr;
	}
	if (mPipelineState) {
		delete mPipelineState;
		mPipelineState = nullptr;
	}
	if (mVertexBuff) {
		delete mVertexBuff;
		mVertexBuff = nullptr;
	}
	for (s32 i = 0; i < 3; i++) {
		if (mConstantBuff[i]) {
			delete mConstantBuff[i];
			mConstantBuff[i] = nullptr;
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// addDrawCommands
// Desc		: コマンドリストにコマンドを追加する 
// Param	: デルタタイム 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 ProcessMeter::addDrawCommands(double delta)
{
	double fps = std::clamp(1.0f / delta, 0.0, 60.0);
	double scale = std::clamp(fps / 60.0, 0.0, 1.0);
	float w = mWidth * 0.01f;
	float h = mHeight - (mHeight * scale);
	float x = -1.0f;	// 左上 右に動かすときは+(offsetX / width)
	float y = 1.0f;		// 左上 下に動かすときは-(offsetY / height)
	s32 result;

	// スケール値を調整 
	h = (h < 0.1f) ? 0.1f : h;

	// b1
	MTX44 worldMtx;
	MTX44_Scaling(worldMtx, w, h, 1.0f);
	worldMtx[3][0] = x;
	worldMtx[3][1] = y;
	//MTX44_Transpose(worldMtx, worldMtx);
	result = mConstantBuff[1]->write(mGfxContext->transfer(), worldMtx, sizeof(float)*16);
	if (result < 0) {
		return (-1);
	}

	// b2
	float color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	if (scale < 0.3f) {
		color[0] = 1.0f;
		color[1] = 0.0f;
		color[2] = 0.0f;
	}
	else if (scale < 0.5f) {
		color[0] = 1.0f;
		color[1] = 1.0f;
		color[2] = 0.0f;
	}
	else if (scale < 0.8f) {
		color[0] = 0.0f;
		color[1] = 1.0f;
		color[2] = 0.0f;
	}
	result = mConstantBuff[2]->write(mGfxContext->transfer(), color, sizeof(float)*4);
	if (result < 0) {
		return (-1);
	}

	// コマンド 	
	CommandContext *drawCmd = mGfxContext->drawCommand();
	ID3D12GraphicsCommandList *list = drawCmd->list();
	list->SetGraphicsRootSignature(mRootSignature->get());
	list->SetPipelineState(mPipelineState->get());
	list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
	list->IASetVertexBuffers(0, 1, mVertexBuff->view());
	list->SetGraphicsRootConstantBufferView(0, mConstantBuff[0]->gpuAddr());
	list->SetGraphicsRootConstantBufferView(1, mConstantBuff[1]->gpuAddr());
	list->SetGraphicsRootConstantBufferView(2, mConstantBuff[2]->gpuAddr());
	list->DrawInstanced(mVertexBuff->numVertices(), 1, 0, 0);
	return (0);
}

}	// c62emu

