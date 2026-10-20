//--------------------------------------------------------------------------------------------------
// File		: aur_rasterizer.cpp
// Desc		: Aurora シェーダーグルー 
//--------------------------------------------------------------------------------------------------
#include "aur_rasterizer.h"
#include "common/logger.h"
#include "devices/d3d12/shader/devices_shader_generated.h"
#include <vector>

// 正規スクリーン座標(xs, ys, zs)は 1.0.15（32768 = 1.0）。
// 画面に映る範囲は -1.0 <= xs < 1.0（上端は限りなく1.0に近い値）。
// 論理領域(-7.0 <= x < 8.0 など)は、16bitに切り詰める前の値に対する範囲と解釈している。
// そのためRasterVertexのx, y, zはs32で、切り詰め前の値を受け取る。
// CAUTION: この解釈はマニュアルの記述から推測したもの。確認できていない 
#define	AUR_XS_FRAC_BITS	(15)
#define	AUR_XS_ONE			(1 << AUR_XS_FRAC_BITS)
#define	AUR_NSC_MIN_XY		(-7 * AUR_XS_ONE)			// -7.0 <= x, y
#define	AUR_NSC_MAX_XY		(8 * AUR_XS_ONE)			// x, y < 8.0
#define	AUR_NSC_MIN_Z		(-17 * AUR_XS_ONE / 2)		// -8.5 <= z
#define	AUR_NSC_MAX_Z		(7 * AUR_XS_ONE)			// z <= 7.0
#define	AUR_DEV_MIN			(-4088)
#define	AUR_DEV_MAX			(4096)
 
// TE control registerのBCE（Backface Cull Enable）
#define	AUR_CR_BCE	(1 << 2)
 
// 表は反時計回り(CCW)で定義する（マニュアル）。
// デバイス座標はyが下向きなので、画面上でCCWの三角形は外積(cross)が負になる。
// 外積がこの符号なら裏向き（時計回り）としてカルする。
// scy が負（通常の設定。例: scx=128, scy=-128）であることが前提。
// CAUTION: 向きの判定をデバイス座標と正規スクリーン座標のどちらで行うかは未確認 
#define	AUR_BACKFACE_CROSS_SIGN	(+1)

// TE control registerのRJM（Reject mode）
// 2頂点または3頂点のx,yが重なったとき、0=描画せず破棄、1=描画する 
#define	AUR_CR_RJM	(1 << 9)

namespace c62emu {

//--------------------------------------------------------------------------------------------------
// ScaleFrac
// Desc		: (scale * v) >> 15 を32bitのまま求める。scaleは1.15.0（s16）、vは1.0.15
//			: v = vi * 32768 + vf と分けると、(scale * v) >> 15 = scale * vi + ((scale * vf) >> 15)
//			: になり、算術右シフトの結果も元の式と同じになる
// Param	: スケール
//			: 値
// Return	: 整数に直した値
//--------------------------------------------------------------------------------------------------
static s32 ScaleFrac(s32 scale, s32 v)
{
	s32 vi = v >> AUR_XS_FRAC_BITS;				// 整数部（算術右シフト）
	s32 vf = v & (AUR_XS_ONE - 1);				// 小数部（0..32767）
	return (scale * vi + ((scale * vf) >> AUR_XS_FRAC_BITS));
}

//--------------------------------------------------------------------------------------------------
// AurRasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::AurRasterizer(GraphicsContext *gfxContext)
{
	mGfxContext = gfxContext;	// 破棄してはならない 
	mCompute = nullptr;
	mDBuff[0] = nullptr;
	mDBuff[1] = nullptr;
	mZBuff = nullptr;
	mBack = 0;
}
//--------------------------------------------------------------------------------------------------
// ~AurRasterizer
// Desc		: デストラクタ 
// Param	: グラフィックスコンテキスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::~AurRasterizer()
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
s32 AurRasterizer::init(ID3D12Device *dev)
{
	s32 result = InitBuffers(dev);
	if (result < 0) {
		return (-1);
	}

	// 1=ラスタ=1グループ（256スレッド）
	VideoTransfer::INIT_PARAM initParam = {1, AUR_BUFF_H, 1};
	Rasterizer *computeAur = new Rasterizer(mGfxContext, this);
	result = computeAur->init(dev, gAurRasterizerCsh, gAurRasterizerCshSize, &initParam);
	if (result < 0) {
		delete computeAur;
		C62EMU_LOG_ERROR("devices", "AurRasterizer: failed to initialize Rasterizer.");
		return (-1);
	}
	mCompute = computeAur;

	return (0);
}
//--------------------------------------------------------------------------------------------------
// shutdown
// Desc		: 終了処理 
// Param	: なし 
// Return	: 常に0 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::shutdown()
{
	if (mCompute) {
		delete mCompute;
		mCompute = nullptr;
	}
	for (s32 i = 0; i < 2; i++) {
		if (mDBuff[i]) {
			delete mDBuff[i];
			mDBuff[i] = nullptr;
		}
	}
	if (mZBuff) {
		delete mZBuff;
		mZBuff = nullptr;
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
s32 AurRasterizer::dispatch()
{
	if (!mCompute) {
		C62EMU_LOG_WARN("devices", "AurRasterizer::dispatch(): not initialized.");
		return (-1);
	}
	s32 result = mCompute->dispatch();
	if (result < 0) {
		return (-1);
	}

	return (mCompute->sync());
}
//--------------------------------------------------------------------------------------------------
// readBack
// Desc		: backバッファを読み出す 
// Param	: 出力先（AUR_BUFF_W * AUR_BUFF_H の要素） 
// Return	:  0=成功  
//			: -1=失敗 
//--------------------------------------------------------------------------------------------------
s32 AurRasterizer::readBack(u32 *out)
{
	s32 result = mDBuff[mBack]->read(
		mGfxContext->transfer(),
		out,
		sizeof(u32) * AUR_BUFF_W * AUR_BUFF_H);
	return (result);
}
//--------------------------------------------------------------------------------------------------
// drawTriangle
// Desc		: 三角形をラスタライズする 
// Param	: 頂点リスト 
//			: window clip register x4
//			: window scale registger x4 
//			: TE control register
// Return	: 描画される画素数の見積もり。リジェクトなら0
//--------------------------------------------------------------------------------------------------
u32 AurRasterizer::drawTriangle(
	const IAurRasterizer::VERTEX v[3], const s16 *clip, const s16 *st, u16 cr)
{
	TRIANGLE tri;
	if (!SetupTriangle(&tri, v, clip, st, cr)) {
		return (0);
	}
	mQueue.push_back(tri);
	return (tri.pixels);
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
s32 AurRasterizer::InitBuffers(ID3D12Device *dev)
{
	DescriptorContext *d = mGfxContext->descriptorContext();
	const u32 count = AUR_BUFF_W * AUR_BUFF_H;

	ComputeBuffer **targets[3] = {
		&mDBuff[0],
		&mDBuff[1],
		&mZBuff
	};
	s32 result = -1;
	for (s32 i = 0; i < 3; i++) {
		ComputeBuffer *buff = new ComputeBuffer(d);
		*targets[i] = buff;
		
		// 初期化 
		result = buff->init(
			dev,
			DXGI_FORMAT_R32_UINT,
			ComputeBuffer::VIEW_TYPE_TYPED_UAV,
			count,
			sizeof(u32),
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS);
		if (result < 0) {
			break;
		}

		// クリア 
		std::vector<u32> zeros(count, 0);
		result = buff->write(
			mGfxContext->transfer(), zeros.data(), sizeof(u32) * count);
		if (result < 0) {
			break;
		}
	}

	// エラーだった場合破棄 
	if (result < 0) {
		for (s32 i = 0; i < 3; i++) {
			delete *targets[i];
			*targets[i] = nullptr;
		}
		return (-1);
	}
	return (0);
}
//--------------------------------------------------------------------------------------------------
// SetupTriangle
// Desc		: セットアップ 
// Param	: 出力先 
//			: 頂点リスト 
//			: window clip register x4
//			: window scale register x4
//			: TE control register
// Return	: 真=セットアップ 
//			: 偽=リジェクト 
//--------------------------------------------------------------------------------------------------
bool AurRasterizer::SetupTriangle(
	TRIANGLE *out,
	const IAurRasterizer::VERTEX v[3],
	const s16 *clip,
	const s16 *st,
	u16 cr)
{
	out->area = 0;
	out->pixels = 0;

	// window clip register
	s32 left	= clip[0] & 0x1ff;
	s32 top		= clip[1] & 0xff;
	s32 right	= clip[2] & 0x1ff;
	s32 bottom	= clip[3] & 0xff;

	// チェック 
	for (s32 i = 0; i < 3; i++) {

		// リジェクト1
		{
			// 透視投影の W が 0 以下（ビュー座標系のZがfより大きい）。
			// 割り算ができないため、その頂点を含むプリミティブはリジェクトされる。
			// TEはこのとき 1/W = 0 を渡す
			if (v[i].rw <= 0) {
				return (false);
			}

			// 正規スクリーン座標系の論理領域外 
			if ((v[i].x < AUR_NSC_MIN_XY) || (v[i].x >= AUR_NSC_MAX_XY) ||
				(v[i].y < AUR_NSC_MIN_XY) || (v[i].y >= AUR_NSC_MAX_XY) ||
				(v[i].z < AUR_NSC_MIN_Z)  || (v[i].z > AUR_NSC_MAX_Z)) {
				return (false);
			}
		}

		// 正規スクリーン座標からデバイス座標へ変換 
		{
			//   xd = scx * xs + trx
			//   yd = scy * ys + try
			//   zd = 65536 * zs + 65535
			// scx, trx, scy, try は 1.15.0（符号付き整数）。xs, ys, zs は小数(1.0.15)なので、
			// 積を15bit算術右シフトして整数にする。
			// 積はs32を超えるため、ScaleFrac()で整数部と小数部に分けて計算する（結果は同じ）。
			// 透視除算(1/Wを掛ける)はTEのtransformVertexで済んでいる。ここでは行わない
			out->p[i].dx = ScaleFrac(st[0], v[i].x) + st[1];
			out->p[i].dy = ScaleFrac(st[2], v[i].y) + st[3];
			out->p[i].z = 2 * v[i].z + 65535;
			out->p[i].c = v[i].C;
		}

		// リジェクト2: デバイス座標系の論理領域外 
		if ((out->p[i].dx < AUR_DEV_MIN) || (out->p[i].dx >= AUR_DEV_MAX) ||
			(out->p[i].dy < AUR_DEV_MIN) || (out->p[i].dy >= AUR_DEV_MAX)) {
			return (false);
		}
	}

	// 外積。符号が向き、絶対値の半分が面積。
	// デバイス座標は-4088以上4096未満なので、差は8192未満。積の差は2^27に収まる
	s32 cross = (out->p[1].dx - out->p[0].dx) * (out->p[2].dy - out->p[0].dy)
			  - (out->p[2].dx - out->p[0].dx) * (out->p[1].dy - out->p[0].dy);
	// 面積0。塗る画素がないので、通常は捨てる。
	// ただし、頂点が重なっていてRJM=1のときは捨てない（シェーダーに渡す）。
	// CAUTION: RJM=1のとき実機が何を描くかはマニュアルに記述がない。
	//			ここでは捨てないことだけを実装し、描画内容（線・点など）は
	//			シェーダー側の仕事とする。重なりの判定はデバイス座標で行っているが、
	//			マニュアルの「スクリーン座標系」がどちらかは未確認 
	bool degenerate = (cross == 0);
	if (degenerate) {
		bool overlap =
			((out->p[0].dx == out->p[1].dx) && (out->p[0].dy == out->p[1].dy)) ||
			((out->p[1].dx == out->p[2].dx) && (out->p[1].dy == out->p[2].dy)) ||
			((out->p[0].dx == out->p[2].dx) && (out->p[0].dy == out->p[2].dy));
		if (!(overlap && (cr & AUR_CR_RJM))) {
			return (false);
		}
	}

	// バックフェイスカル 
	// 向きを持たない（面積0）三角形は対象外とする。
	// CAUTION: 面積0にBCEが効くかはマニュアルに記述がない 
	if (!degenerate && (cr & AUR_CR_BCE) && ((cross < 0) == (AUR_BACKFACE_CROSS_SIGN < 0))) {
		return (false);
	}

	// エリア 
	u32 absCross = (u32)((cross < 0) ? -cross : cross);
	u32 area = (absCross + 1) / 2;
	out->area = area;
 
	// XYクリップ：bboxをクリップ矩形で絞る 
	s32 minX = out->p[0].dx, maxX = out->p[0].dx;
	s32 minY = out->p[0].dy, maxY = out->p[0].dy;
	for (s32 i = 1; i < 3; i++) {
		if (out->p[i].dx < minX) {
			minX = out->p[i].dx;
		}
		if (out->p[i].dx > maxX) {
			maxX = out->p[i].dx;
		}
		if (out->p[i].dy < minY) {
			minY = out->p[i].dy;
		}
		if (out->p[i].dy > maxY) {
			maxY = out->p[i].dy;
		}
	}
	if (minX < left) {
		minX = left;
	}
	if (minY < top) {
		minY = top;
	}
	if (maxX > right) {
		maxX = right;
	}
	if (maxY > bottom) {
		maxY = bottom;
	}

	// 全部クリップ矩形の外。頂点は論理領域内なのでリジェクトではなくクリップ 
	if ((minX > maxX) || (minY > maxY)) {
		return (false);	
	}

	// bbox
	out->minX = minX;
	out->maxX = maxX;
	out->minY = minY;
	out->maxY = maxY;
 
	// 画素数の見積もり。面積と、クリップ後のbbox面積の小さい方。
	// Zクリップ(zdが0..65535の外)で落ちる画素は見積もりに含めない。
	// クリップ矩形は最大512x256なのでu32に収まる
	u32 w = (u32)(maxX - minX + 1);
	u32 h = (u32)(maxY - minY + 1);
	u32 bbox = w * h;
	if (degenerate) {
		// 面積0。描かれるとすれば線か点なので、長い方の辺の画素数とする。
		// CAUTION: 実機の画素数は不明。見積もり 
		out->pixels = (w > h) ? w : h;
	}
	else {
		out->pixels = (area < bbox) ? area : bbox;
	}

	// 描画対象 
	return (true);	
}

//--------------------------------------------------------------------------------------------------
// ラスタライザ本体 
//--------------------------------------------------------------------------------------------------
// Rasterizer
// Desc		: コンストラクタ 
// Param	: グラフィックスコンテキスト 
//			: オーナー 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::Rasterizer::Rasterizer(
	GraphicsContext *gfxContext,
	AurRasterizer *owner)
	: VideoTransfer(gfxContext)
{
	// 破棄してはならない 
	mOwner = owner;
}
//--------------------------------------------------------------------------------------------------
// ~Rasterizer
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
AurRasterizer::Rasterizer::~Rasterizer()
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
void AurRasterizer::Rasterizer::BuildTables(RootSignature *rootSig)
{
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 0, 1, 0);	// u0 バックバッファ 
	rootSig->addTable(D3D12_DESCRIPTOR_RANGE_TYPE_UAV, 1, 1, 0);	// u1 Zバッファ 
}
//--------------------------------------------------------------------------------------------------
// BindResources
// Desc		: 追加バッファをコマンドリストに追加するコールバック 
// Param	: ID3D12GraphicsCommandList*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::Rasterizer::BindResources(ID3D12GraphicsCommandList *list)
{
	list->SetComputeRootDescriptorTable(0, mOwner->dbuffBack()->handleGpu());
	list->SetComputeRootDescriptorTable(1, mOwner->zbuff()->handleGpu());
}
//--------------------------------------------------------------------------------------------------
// BarrierResources
// Desc		: リソースバリアコマンド発行 
// Param	: CommandContext*
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void AurRasterizer::Rasterizer::BarrierResources(CommandContext *cmd)
{
	cmd->resourceBarrier(mOwner->dbuffBack()->get()->resource());
	cmd->resourceBarrier(mOwner->zbuff()->get()->resource());
}


//--------------------------------------------------------------------------------------------------
// アクセス関数 
//--------------------------------------------------------------------------------------------------
// CreateAurRasterizer
// Desc		: この関数で生成する 
// Param	: D3D12Graphicsへのポインタ 
// Return	: 生成後のポインタ 
//--------------------------------------------------------------------------------------------------
AurRasterizer *CreateAurRasterizer(D3D12Graphics *gfx)
{
	AurRasterizer *rasterizer = new AurRasterizer(gfx->gfxContext());
	s32 result = rasterizer->init(gfx->dev());
	if (result < 0) {
		C62EMU_LOG_ERROR("devices", "CreatetAurRasterizer is failed");
		delete rasterizer;
		return (nullptr);
	}
	return (rasterizer);
}
//--------------------------------------------------------------------------------------------------
// AsIRasterizer
// Desc		: IRasterizerにキャストして返す 
// Param	: AurRasterizerのポインタ 
// Return	: IRasterizer*
//--------------------------------------------------------------------------------------------------
IRasterizer *AsIRasterizer(AurRasterizer *rasterizer)
{
	return (static_cast<IRasterizer*>(rasterizer));
}

}	// c62emu

