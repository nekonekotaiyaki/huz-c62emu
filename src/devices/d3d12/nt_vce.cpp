//--------------------------------------------------------------------------------------------------
// File		: nt_vce.cpp
// Desc		: New鉄観音 シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "nt_vce.h"
#include "nt_vdcsel.h"
#include "king_rasterizer.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"

#define	OUT_TEX_W	(NTVCE_HORIZONTAL_RESO * 2)
#define	OUT_TEX_H	(NTVCE_VERTICAL_RESO * 2)

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// NtVce
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVce::NtVce(GraphicsContext *gfxContext)
{
	mGfxContext = gfxContext;	// 破棄してはならない 
	mCompute = nullptr;

	// コンピュート用追加バッファ 
	mPlttRAM = nullptr;
	mVirtualScreen = nullptr;
	mRegsPerRaster = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~NtVce
// Desc		: デストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVce::~NtVce()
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
s32 NtVce::init(ID3D12Device *dev)
{
	s32 result = InitAdditionalBuffers(dev);
	if (result < 0) {
		return (-1);
	}

	u32 groupX = 1;
	u32 groupY = NTVCE_VERTICAL_RESO;
	u32 groupZ = 1;
	ComputeVideoOut::INIT_PARAM initParam = {
		OUT_TEX_W,
		OUT_TEX_H,
		groupX,
		groupY,
		groupZ
	};

	Vce *vce = new Vce(
		mGfxContext,
		mPlttRAM,
		mVirtualScreen,
		mRegsPerRaster);
	result = vce->init(dev, gNtVceCsh, gNtVceCshSize, &initParam);
	//result = vce->init(dev, gNtVceDebugCsh, gNtVceCshDebugSize, &initParam);
	if (result < 0) {
		delete vce;
		C62EMU_LOG_ERROR("devices", "NtVce: failed to initialize Vce.");
		return (-1);
	}
	mCompute = vce;

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 NtVce::shutdown()
{
	// ダミーのピクセルバッファ 
	if (mDummyBuffer) {
		delete mDummyBuffer;
		mDummyBuffer = nullptr;
	}

	if (mPlttRAM) {
		delete mPlttRAM;
		mPlttRAM = nullptr;
	}
	if (mVirtualScreen) {
		delete mVirtualScreen;
		mVirtualScreen = nullptr;
	}
	if (mRegsPerRaster) {
		delete mRegsPerRaster;
		mRegsPerRaster = nullptr;
	}

	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// VideoOutSourceの仮想関数のオーバーライド  
//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: ディスパッチ 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 NtVce::dispatch()
{
	if (mCompute) {
		return (mCompute->dispatch());
	}
	C62EMU_LOG_WARN("devices", "NtVce::dispatch(): not initialized.");
	return (-1);
}
//--------------------------------------------------------------------------------------------------
// texture
// Desc		: 出力テクスチャを取得する 
// Param	: なし 
// Return	: Texurte2D* 
//--------------------------------------------------------------------------------------------------
Texture2D *NtVce::texture()
{
	if (mCompute) {
		return (mCompute->texture());
	}
	C62EMU_LOG_WARN("devices", "NtVce::texture(): not initialized.");
	return (nullptr);
}
//--------------------------------------------------------------------------------------------------
// IVceの仮想関数のオーバーライド  
//--------------------------------------------------------------------------------------------------
// output
// Desc		: IVceのバッファの書き出 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVce::output()
{
	s32 result;
	if (mPlttRAM) {
		result = mPlttRAM->write(
			mGfxContext->transfer(),
			(void*)mPlttSnap,
			sizeof(u32) * 512 * NTVCE_VERTICAL_RESO);
		if (result < 0) {
			C62EMU_LOG_WARN("devices", "NtVce::output: failed to update palette RAM.");
		}
	}
	if (mRegsPerRaster) {
		result = mRegsPerRaster->write(
			mGfxContext->transfer(),
			(void*)mRegSnap,
			sizeof(u32) * 0x16 * NTVCE_VERTICAL_RESO);
		if (result < 0) {
			C62EMU_LOG_WARN("devices", "NtVce::output: failed to update registers.");
		}
	}
}
//--------------------------------------------------------------------------------------------------
// latchRaster
// Desc		: Hsyncごとのラッチ 
// Param	: ラスター番号  
//			: レジスタテーブル 
//			: パレットRAM
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVce::latchRaster(s32 raster, u16 *vceRegs, u16 *plttRAM)
{
	u32	*regAddr = &mRegSnap[raster * 0x16];
	u32	*plttAddr = &mPlttSnap[raster * 512];

	// レジスタ 
	for (s32 i = 0; i < 0x16; i++) {

		u16 value = vceRegs[i];

		// CRの8-13ビットが対象 
		if (i == 0x00) {
			value = (value & ~0x7c00) | (value & 0x7c00);
		}

		// スナップショット 
		*regAddr = (u32)value;
		regAddr++;
	}

	// パレット 
	for (s32 i = 0; i < 512; i++) {
		*plttAddr = (u32)plttRAM[i];
		plttAddr++;
	}
}
//--------------------------------------------------------------------------------------------------
// latchScreen
// Desc		: Vsyncごとのラッチ 
// Param	: コントロールレジスタ 
//			: ステータスレジスタの偶数奇数ビット
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVce::latchScreen(u16 CR, u16 oddEven)
{
	// 空きフィールドに置かせてもらう 
	if (oddEven) {
		CR |= (1 << 15);
	}

	// CRをコピー。最上位ビットも有効化  
	for (s32 i = 0; i < NTVCE_VERTICAL_RESO; i++) {
		u32	*regAddr = &mRegSnap[i * 0x16];
		u16 value = (u16)regAddr[0x00];
		regAddr[0x00] = (value & ~0x80cf) | (CR & 0x80cf);
	}
}
//--------------------------------------------------------------------------------------------------
// attachVideoDevice
// Desc		: ビデオデバイスの出力バッファをVCEに接続する 
// Param	: VDC
//			: KING
//			: RAINBOW
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVce::attachVideoDevice(IVdcSelector *vdc, IKingRasterizer *king, IRainRasterizer *rainbow)
{
	NtVdcSelector *sel = dynamic_cast<NtVdcSelector*>(vdc);
	KingRasterizer *kingRasterizer = dynamic_cast<KingRasterizer*>(king);
	((Vce*)mCompute)->setVdc(sel->pixelVdc());
	((Vce*)mCompute)->setKing(kingRasterizer->pixelKing());
	((Vce*)mCompute)->setRainbow(mDummyBuffer);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// InitAdditionalBuffers
// Desc		: 追加バッファの初期化 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 NtVce::InitAdditionalBuffers(ID3D12Device *dev)
{
	std::vector<ComputeBuffer*> buffers;
	DescriptorContext *d = mGfxContext->descriptorContext();

	// 必要なデータを定義 
	struct PARAM {
		DXGI_FORMAT format;
		ComputeBuffer::VIEW_TYPE type;
		u32 count;
		u32 stride;
		D3D12_RESOURCE_STATES state;
	} params[] = {
		// pixelBuffer
		{
			DXGI_FORMAT_R32_UINT,
			ComputeBuffer::VIEW_TYPE_TYPED_UAV,
			NTVCE_HORIZONTAL_RESO * NTVCE_VERTICAL_RESO,
			sizeof(u32),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS
		},
		// plttRAM
		{
			DXGI_FORMAT_R32_UINT,
			ComputeBuffer::VIEW_TYPE_TYPED_UAV,
			NTVCE_VERTICAL_RESO,
			512 * sizeof(u32),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS
		},
		// virtualScreen
		{
			DXGI_FORMAT_R32_UINT,
			ComputeBuffer::VIEW_TYPE_TYPED_UAV,
			OUT_TEX_W * OUT_TEX_H,
			sizeof(u32),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS
		},
		// regsPerRaster
		{
			DXGI_FORMAT_UNKNOWN,
			ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
			NTVCE_VERTICAL_RESO,
			0x16 * sizeof(u32),
			D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE
		},
	};
	s32 result;
	s32 n = sizeof(params) / sizeof(PARAM);
	for (s32 i = 0; i < n; i++) {
		PARAM *initParam = &params[i];
		ComputeBuffer *buff = new ComputeBuffer(d);
		result = buff->init(
			dev,
			initParam->format,
			initParam->type,
			initParam->count,
			initParam->stride,
			initParam->state);
		if (result < 0) {
			break;
		}
		buffers.push_back(buff);
	}
	if (result < 0) {
		for (auto buffer : buffers) {
			delete buffer;
		}
		return (-1);
	}
	mDummyBuffer = buffers[0];
	mPlttRAM = buffers[1];
	mVirtualScreen = buffers[2];
	mRegsPerRaster = buffers[3];
	return (0);
}



//--------------------------------------------------------------------------------------------------
// VCEコンピュート本体 
//--------------------------------------------------------------------------------------------------
// Vce
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: パレットRAMバッファ 
//			: 仮想スクリーンバッファ 
//			: レジスタバッファ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVce::Vce::Vce(
	GraphicsContext *gfxContext,
	ComputeBuffer *plttRAM,
	ComputeBuffer *virtualScreen,
	ComputeBuffer *regsPerRaster)
	: ComputeVideoOut(gfxContext)
{
	// 破棄してはならない 
	// pixelVdc, pixelKing, pixelRainbowはセッターで設定される 
	mPixelVdc = nullptr;
	mPixelKing = nullptr;
	mPixelRainbow = nullptr;
	mPlttRAM = plttRAM;
	mVirtualScreen = virtualScreen;
	mRegsPerRaster = regsPerRaster;
}
//--------------------------------------------------------------------------------------------------
// ~Vce
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVce::Vce::~Vce()
{
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// BuildAdditionalTables
// Desc		: RootSignatureに追加バッファを登録するコールバック 
// Param	: 登録先ルートシグネチャ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVce::Vce::BuildAdditionalTables(RootSignature *rootSig)
{
	// u0はOutBuffで予約 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 1, 0);	// u2
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 3, 1, 0);	// u3
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 4, 1, 0);	// u4
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 5, 1, 0);	// u5
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, 0);	// t0
}
//--------------------------------------------------------------------------------------------------
// BindAdditionalResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVce::Vce::BindAdditionalResources(ID3D12GraphicsCommandList *list)
{
	// セット前は帰る 
	if (!mPixelVdc || !mPixelKing || !mPixelRainbow) {
		C62EMU_LOG_WARN("devices", "NtVce::BindAdditionalResource(): pixelBuffer is not set.");
		return;
	}

	// 0=u0, 1=b0 OutBuffとConstantBuffで予約 
	list->SetComputeRootDescriptorTable(2, mPixelVdc->handleGpu());
	list->SetComputeRootDescriptorTable(3, mPixelKing->handleGpu());
	list->SetComputeRootDescriptorTable(4, mPixelRainbow->handleGpu());
	list->SetComputeRootDescriptorTable(5, mPlttRAM->handleGpu());
	list->SetComputeRootDescriptorTable(6, mVirtualScreen->handleGpu());
	list->SetComputeRootDescriptorTable(7, mRegsPerRaster->handleGpu());
}


//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateNtVce
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
NtVce *CreateNtVce(D3D12Graphics *gfx)
{
	NtVce *vce = new NtVce(gfx->gfxContext());
	s32 result = vce->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreatetVce is failed");
		delete vce;
		return (nullptr);
	}
	return (vce);
}
//--------------------------------------------------------------------------------------------------
// AsVideoOutSource
// Desc		: VideoOutSourceにキャストして返す 
// Param	: NtVceのポインタ 
// Return	: VideoOutSource*
//--------------------------------------------------------------------------------------------------
VideoOutSource *AsVideoOutSource(NtVce *vce)
{
	return (static_cast<VideoOutSource*>(vce));
}

}	// c62emu

