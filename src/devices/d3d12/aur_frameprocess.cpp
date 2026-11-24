//--------------------------------------------------------------------------------------------------
// File		: aur_frameprocess.cpp
// Desc		: Aurora フレームプロセス シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "aur_frameprocess.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <vector>
#include <algorithm>

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// AurFrameProcess
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::AurFrameProcess(GraphicsContext *gfxContext)
{
	mGfxContext = gfxContext;	// 破棄してはならない 
	mCompute = nullptr;
	mFrameBuff[0] = nullptr;
	mFrameBuff[1] = nullptr;
	mZBuff = nullptr;
	mProcessBuff = nullptr;
	mCtl = nullptr;
	mFrameBack = 0;
}
//--------------------------------------------------------------------------------------------------
// ~AurFrameProcess
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::~AurFrameProcess()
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
s32 AurFrameProcess::init(ID3D12Device *dev)
{
	s32 result = InitBuffers(dev);
	if (result < 0) {
		return (-1);
	}

	// 1グループ=1ラスタ（256スレッド）。物理256x256画素 
	VideoTransfer::INIT_PARAM initParam = {1, AUR_BUFF_H, 1};
	Processor *processor = new Processor(mGfxContext, this);
	result = processor->init(dev, gAurFrameProcessCsh, gAurFrameProcessCshSize, &initParam);
	if (result < 0) {
		delete processor;
		C62EMU_LOG_ERROR("devices", "AurFrameProcess: failed to initialize Processor.");
		return (-1);
	}
	mCompute = processor;
	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	if (mCtl) {
		delete mCtl;
		mCtl = nullptr;
	}
	if (mProcessBuff) {
		delete mProcessBuff;
		mProcessBuff = nullptr;
	}
	if (mZBuff) {
		delete mZBuff;
		mZBuff = nullptr;
	}
	for (s32 i = 0; i < 2; i++) {
		if (mFrameBuff[i]) {
			delete mFrameBuff[i];
			mFrameBuff[i] = nullptr;
		}
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// pushTriangle
// Desc		: 三角形の処理を積む。描き込み先は、いまのbackになる 
// Param	: セットアップ済みの三角形 
//			: PE mask register（Display bufferへの書き込みマスク）
//			: PE target register（WBEN：Display / Z bufferの書き込み許可）
//			: PE control register（ZCAT：Z比較を常に真にする）
//			: PE clear Z value register（Hidden clearの、未描画の画素とのZ比較に使う）
//			: Display control register（HCE：Hidden clear）
//			: PE I-C mask register（色のIとCの境界）
//			: TE control register（ICM：I-Cカラーモード、MSH：メッシュ禁止）
//			: TE mesh pattern register
//			: PE flash IC value register
// Return	: 真=積んだ 
//			: 偽=キューが満杯で捨てた 
//--------------------------------------------------------------------------------------------------
bool AurFrameProcess::pushTriangle(
	const TRIANGLE *tri,
	u16 peMask,
	u16 peTarget,
	u16 peControl,
	u16 peClearZ,
	u16 dpctl,
	u16 icMask,
	u16 teControl,
	u16 meshPattern,
	u16 flashIc)
{
	// クリアのために、少し空けておく 
	if (mQueue.size() >= (AUR_QUEUE_MAX - AUR_QUEUE_RESERVE)) {
		return (false);
	}

	PE_PROCESS process = {};
	process.kind = PE_PROCESS_TRIANGLE;
	process.buffer = mFrameBack;
	process.mask = peMask;
	process.peTarget = peTarget;
	process.peControl = peControl;
	process.dpctl = dpctl;
	process.icMask = icMask;
	process.teControl = teControl;
	process.meshPattern = meshPattern;
	process.flashIc = flashIc;
	process.clearZ = peClearZ;
	process.tri = *tri;
	mQueue.push_back(process);
	return (true);
}
//--------------------------------------------------------------------------------------------------
// swap
// Desc		: バッファの切替えとクリア。メモリコントローラの仕事 
// Param	: BSL（Buffer select）
//			: 真=切り替えたあとのbackをクリアする 
//			: PE clear color value register（16bit。上位4bitを含む）
//			: PE clear mask register（1のビットだけクリアされる）
//			: クリアZ 
//			: 真=Hidden clear（切り替えたあとのbackのPVLDを「未描画」にする）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::swap(
	u32 bsl, bool clear, u16 clearColor, u16 clearMask, u16 clearZ, bool hidden)
{
	// frontがBuffer 0ならbackはBuffer 1（mFrameBack=1）
	// CAUTION: BSL=11（切替えなし）のときクリアが走るかは、マニュアルに記述がない。ここでは走らせる 
	switch (bsl) {
	case AUR_FC_BSL_BUFFER0:
		mFrameBack = 1;
		break;
	case AUR_FC_BSL_BUFFER1:
		mFrameBack = 0;
		break;
	case AUR_FC_BSL_SWAP:
		mFrameBack ^= 1;
		break;
	}

	// 通常のクリア。切り替えたあとのbackへ。処理として積み、いままでの三角形のあとに適用する。
	// clear maskが1のビットだけが、clear colorで塗りつぶされる。0のビットは前の値が残る（3.6.9.11）。
	// Display bufferだけにマスクが効く。Z bufferは、clearZで全ビットがクリアされる 
	if (clear) {
		if (mQueue.size() < AUR_QUEUE_MAX) {
			PE_PROCESS process = {};
			process.kind = PE_PROCESS_CLEAR;
			process.buffer = mFrameBack;
			process.mask = clearMask;
			process.clearColor = clearColor;
			process.clearZ = clearZ;
			mQueue.push_back(process);
		}
		else {
			C62EMU_LOG_WARN("devices", "AurFrameProcess::swap(): PE process queue is full. Clear was dropped.");
		}
	}

	// Hidden clear。画素は消さず、PVLDだけを「未描画」にする。
	// 実機は、Video outがfrontを読むときにPVLDを操作する。SWV=1のスワップ（Vsync）のときは、
	// frontは全ラスターが読まれたあとなので、切り替えた時点で全画素が「未描画」になっているのと同じ 
	if (hidden) {
		if (mQueue.size() < AUR_QUEUE_MAX) {
			PE_PROCESS process = {};
			process.kind = PE_PROCESS_INVALIDATE;
			process.buffer = mFrameBack;
			mQueue.push_back(process);
		}
		else {
			C62EMU_LOG_WARN("devices", "AurFrameProcess::swap(): PE process queue is full. Hidden clear was dropped.");
		}
	}
}
//--------------------------------------------------------------------------------------------------
// upload
// Desc		: 積んだ処理をGPUへ送る 
// Param	: なし 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::upload()
{
	if (mQueue.empty()) {
		return (0);
	}
	if (mQueue.size() >= AUR_QUEUE_MAX) {
		C62EMU_LOG_WARN("devices", "AurFrameProcess::upload(): PE process queue is full. Processes were dropped.");
	}
	s32 result = mProcessBuff->write(
		mGfxContext->transfer(), mQueue.data(), (u32)mQueue.size() * sizeof(PE_PROCESS));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::upload(): failed to transfer.");
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// draw
// Desc		: PE_PROCESSをバッファへ適用する 
// Param	: 適用する処理の先頭 
//			: 適用する処理の数 
//			: 真=320x200モード 
// Return	:  0=成功 
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurFrameProcess::draw(u32 first, u32 count, bool wide)
{
	if (count == 0) {
		return (0);
	}
	CONTROL ctl = {first, count, wide ? 1u : 0u, 0};
	s32 result = mCtl->write(mGfxContext->transfer(), &ctl, sizeof(ctl));
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "AurFrameProcess::draw(): failed to transfer.");
		return (-1);
	}
	return (mCompute->dispatchSync());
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
s32 AurFrameProcess::InitBuffers(ID3D12Device *dev)
{
	DescriptorContext *d = mGfxContext->descriptorContext();
	const u32 count = AUR_BUFF_W * AUR_BUFF_H;

	ComputeBuffer **targets[] = {
		&mFrameBuff[0],
		&mFrameBuff[1],
		&mZBuff
	};
	for (s32 i = 0; i < 3; i++) {
		ComputeBuffer *buff = new ComputeBuffer(d);
		*targets[i] = buff;
		
		// 初期化 
		s32 result = buff->init(
			dev,
			DXGI_FORMAT_R32_UINT,
			ComputeBuffer::VIEW_TYPE_TYPED_UAV,
			count,
			sizeof(u32),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		if (result < 0) {
			return (-1);
		}

		// クリア 
		std::vector<u32> zeros(count, 0);
		result = buff->write(
			mGfxContext->transfer(), zeros.data(), sizeof(u32) * count);
		if (result < 0) {
			return (-1);
		}
	}

	// PE_PROCESSのキュー 
	// 確認: StructuredBufferのリソースステートは、このクラスで初めて使うため
	//		NON_PIXEL_SHADER_RESOURCEにしているが、write()での遷移は未確認 
	mProcessBuff = new ComputeBuffer(d);
	s32 result = mProcessBuff->init(
		dev,
		DXGI_FORMAT_UNKNOWN,
		ComputeBuffer::VIEW_TYPE_STRUCTURED_SRV,
		AUR_QUEUE_MAX,
		sizeof(PE_PROCESS),
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
	if (result < 0) {
		return (-1);
	}

	// 定数バッファ。CBVは256バイト単位 
	mCtl = new ConstantBuffer(d);
	result = mCtl->init(dev, 256);
	if (result < 0) {
		return (-1);
	}
	return (0);
}

//--------------------------------------------------------------------------------------------------
// 描画コンピュート本体 
//--------------------------------------------------------------------------------------------------
// Processor
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: オーナー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::Processor::Processor(
	GraphicsContext *gfxContext,
	AurFrameProcess *owner)
	: VideoTransfer(gfxContext)
{
	// 破棄してはならない 
	mOwner = owner;
}
//--------------------------------------------------------------------------------------------------
// ~Processor
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurFrameProcess::Processor::~Processor()
{
}
//--------------------------------------------------------------------------------------------------
// BuildTables
// Desc		: RootSignatureに追加バッファを登録するコールバック 
// Param	: 登録先ルートシグネチャ 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::Processor::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 0, 1, 0);	// b0 Control 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 0, 1, 0);	// t0 PE_PROCESSのキュー 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);	// u0 Frame Buffer 0
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1 Frame Buffer 1
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 2, 1, 0);	// u2 Z Buffer 
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::Processor::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mOwner->control()->handleGpu());
	list->SetComputeRootDescriptorTable(1, mOwner->processBuff()->handleGpu());
	list->SetComputeRootDescriptorTable(2, mOwner->buff(0)->handleGpu());
	list->SetComputeRootDescriptorTable(3, mOwner->buff(1)->handleGpu());
	list->SetComputeRootDescriptorTable(4, mOwner->zbuff()->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurFrameProcess::Processor::BarrierResources(CommandContext *cmd)
{
	cmd->resourceBarrier(mOwner->buff(0)->get()->resource());
	cmd->resourceBarrier(mOwner->buff(1)->get()->resource());
	cmd->resourceBarrier(mOwner->zbuff()->get()->resource());
}

}	// c62emu

