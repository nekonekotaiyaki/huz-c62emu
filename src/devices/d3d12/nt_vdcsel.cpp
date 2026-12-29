//--------------------------------------------------------------------------------------------------
// File		: nt_vdcsel.cpp
// Desc		: New鉄観音 VDCセレクター シェーダーグルー 
//			: c6270A / c6270B / c6273 のバッファを集めて、VCEのPixelVdcに詰める 
//--------------------------------------------------------------------------------------------------
#include "nt_vdcsel.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <vector>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// NtVdcSelector
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVdcSelector::NtVdcSelector(GraphicsContext *gfxContext)
{
	// 破棄してはならない 
	mGfxContext = gfxContext;
	mSupA = nullptr;
	mSupB = nullptr;
	mAurora = nullptr;

	// その他 
	mPixelVdc = nullptr;
	mCompute = nullptr;
	mControl = nullptr;
	mEmpty = nullptr;
}
//--------------------------------------------------------------------------------------------------
// ~NtVdcSelector
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVdcSelector::~NtVdcSelector()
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
s32 NtVdcSelector::init(ID3D12Device *dev)
{
	s32 result = InitBuffers(dev);
	if (result < 0) {
		return (-1);
	}

	// 1ラスタ=1グループ（342スレッド）
	VideoTransfer::INIT_PARAM initParam = { 1, NTVDCSEL_VERTICAL_RESO, 1 };
	Selector *selector = new Selector(mGfxContext, this);
	result = selector->init(dev, gNtVdcSelCsh, gNtVdcSelCshSize, &initParam);
	if (result < 0) {
		delete selector;
		C62EMU_LOG_ERROR("devices", "NtVdcSel: failed to initialize Selector");
		return (-1);
	}
	mCompute = selector;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 NtVdcSelector::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	if (mPixelVdc) {
		delete mPixelVdc;
		mPixelVdc = nullptr;
	}
	if (mControl) {
		delete mControl;
		mControl = nullptr;
	}
	if (mEmpty) {
		delete mEmpty;
		mEmpty = nullptr;
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// dispatch
// Desc		: ディスパッチ 
// Param	: c6273が選択されているかどうか  
//			: 7MHzのドットクロックかどうか 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 NtVdcSelector::dispatch(bool auroraSelected, bool use7MHz)
{
	if (!mCompute) {
		C62EMU_LOG_WARN("devices", "NtVdcSelector::dispatch(): not initialized");
		return (-1);
	}

	// どちらを下位にするかと、1ラインのドット数をシェーダーに伝える 
	const u32 control[] = { auroraSelected ? 1u : 0u, use7MHz ? 1u : 0u };
	s32 result = mControl->write(mGfxContext->transfer(), control, sizeof(control));
	if (result < 0) {
		C62EMU_LOG_WARN("devices", "NtVdcSelector::dispatch(): failed to update control buffer.");
		return (-1);
	}
	result = mCompute->dispatchSync();
	return (result);
}
//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// InitBuffers
// Desc		: バッファの初期化 
// Param	: ID3D12Device*
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 NtVdcSelector::InitBuffers(ID3D12Device *dev)
{
	const u32 dots = NTVDCSEL_HORIZONTAL_RESO * NTVDCSEL_VERTICAL_RESO;

	// コントロール 
	mControl = new ConstantBuffer(mGfxContext->descriptorContext());
	if (mControl->init(dev, sizeof(u32) * 2) < 0) {
		return (-1);
	}

	// 出力先バッファ 
	mPixelVdc = CreateU32Buffer(dev, dots);
	if (!mPixelVdc) {
		return (-1);
	}

	// 入力がないときの代わり。全て0（透明）にしておく 
	mEmpty = CreateU32Buffer(dev, dots);
	if (!mEmpty) {
		return (-1);
	}

	return (0);
}
//--------------------------------------------------------------------------------------------------
// CreateU32Buffer
// Desc		: バッファ作成 
// Paramn	: ID3D12Device*
//			: ドットの数 
// Return	: コンピュートバッファ 
//--------------------------------------------------------------------------------------------------
ComputeBuffer *NtVdcSelector::CreateU32Buffer(ID3D12Device *dev, const u32 dots)
{
	ComputeBuffer *buff = new ComputeBuffer(mGfxContext->descriptorContext());
	s32 result = buff->init(
		dev,
		DXGI_FORMAT_R32_UINT,
		ComputeBuffer::VIEW_TYPE_TYPED_UAV,
		dots,
		sizeof(u32),
		D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
	if (result < 0) {
		delete buff;
		return (nullptr);
	}

	// クリア 
	std::vector<u32> zero(dots, 0);
	result = buff->write(
		mGfxContext->transfer(), zero.data(), (u32)(zero.size() * sizeof(u32)));
	if (result < 0) {
		delete buff;
		return (nullptr);
	}
	return (buff);
}

//--------------------------------------------------------------------------------------------------
// セレクタ本体 
//--------------------------------------------------------------------------------------------------
// Selector
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: オーナー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVdcSelector::Selector::Selector(GraphicsContext *gfxContext, NtVdcSelector *owner)
	: VideoTransfer(gfxContext)
{
	// 破棄してはならない 
	mOwner = owner;
}
//--------------------------------------------------------------------------------------------------
// ~Selector
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
NtVdcSelector::Selector::~Selector()
{
}
//--------------------------------------------------------------------------------------------------
// protected
//--------------------------------------------------------------------------------------------------
// BuildTables
// Desc		: RootSignatureに追加バッファを登録するコールバック 
// Param	: 登録先ルートシグネチャ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVdcSelector::Selector::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);		// u0 c6270A
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);		// u1 c6270B
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 1, 0);		// u2 c6273
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 3, 1, 0);		// u3 pixelVdc
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 0, 1, 0);		// b0 コントロール 
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVdcSelector::Selector::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mOwner->pixelSupA()->handleGpu());
	list->SetComputeRootDescriptorTable(1, mOwner->pixelSupB()->handleGpu());
	list->SetComputeRootDescriptorTable(2, mOwner->pixelAur()->handleGpu());
	list->SetComputeRootDescriptorTable(3, mOwner->pixelVdc()->handleGpu());
	list->SetComputeRootDescriptorTable(4, mOwner->control()->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void NtVdcSelector::Selector::BarrierResources(CommandContext *cmd)
{
	// 書き込み先をVCEが読む前に確定させる 
	cmd->resourceBarrier(mOwner->pixelVdc()->get()->resource());
}

//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateNtVdcSelector
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
NtVdcSelector *CreateNtVdcSelector(D3D12Graphics *gfx)
{
	NtVdcSelector *selector = new NtVdcSelector(gfx->gfxContext());
	s32 result = selector->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreateNtVdcSel is failed");
		delete selector;
		return (nullptr);
	}
	return (selector);
}
//--------------------------------------------------------------------------------------------------
// AsIVdcSelector
// Desc		: IVdcSelectorにキャストして返す 
// Param	: NtVdcSelectorのポインタ 
// Return	: IVdcSelector*
//--------------------------------------------------------------------------------------------------
IVdcSelector *AsIVdcSelector(NtVdcSelector *selector)
{
	return (static_cast<IVdcSelector*>(selector));	
}

}	// c62emu

