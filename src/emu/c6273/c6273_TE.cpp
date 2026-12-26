//--------------------------------------------------------------------------------------------------
// File		: c6273_TE.cpp
// Desc		: AURORA コマンドバスデバイス（Transform & lighting Engine） 
//--------------------------------------------------------------------------------------------------
#include "c6273_TE.h"
#include "c6273_reg.h"
#include "c6273_timing.h"
#include <stdio.h>

namespace c62emu {
namespace c6273 {

//--------------------------------------------------------------------------------------------------
// TE
// Desc		: コンストラクタ 
// Param	: コマンドバス 
//			: コマンドプロセッサ 
//			: ラスタライザ 
//			: ピクセルFIFO 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TE::TE(
	ICmdBus *bus,
	CmdProcessor *cmdProcessor,
	IAurRasterizer *r,
	PixelFifo *pixelFifo)
{
	// 破棄しちゃダメ 
	mBus = bus;
	mCmdProcessor = cmdProcessor;
	mRasterizer = r;
	mPixelFifo = pixelFifo;

	// その他 
	mReg = new TERegister();
	// コア演算器はTEに1つ。行列演算とライト演算で共有する 
	mCore = new TECopCore();
	mCop = new TECopMtx(mReg, mCore);
	mLight = new TECopLight(mReg, mCore);
	mClip = new TEClip();
	mPolyPrev = {};
	mPolyBack = false;
}
//--------------------------------------------------------------------------------------------------
// ~TE
// Desc		: デストラクタ 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
TE::~TE()
{
	delete mReg;
	delete mCop;
	delete mLight;
	delete mClip;
	delete mCore;
}
//--------------------------------------------------------------------------------------------------
// attachPE
// Desc		: PEを接続する
// Param	: PE
// Return	: なし
//--------------------------------------------------------------------------------------------------
void TE::attachPE(IPEBus *pe)
{
	mClip->attachPE(pe);
}
//--------------------------------------------------------------------------------------------------
// reset
// Desc		: リセット 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::reset()
{
	// コントロールレジスタ以外は不定 
	mReg->writeControl(0x0000);
}
//--------------------------------------------------------------------------------------------------
// onPacket
// Desc		: パケット取得 
// Param	: ワード 
// Return	: コマンドステータス 
//--------------------------------------------------------------------------------------------------
s32 TE::onPacket(u16 data)
{
	s32 result = mCmdProcessor->fetch(data);
	if (result < 0) {
		mBus->onError();
	}
	return (result);
}
//--------------------------------------------------------------------------------------------------
// pushStripV
// Desc		: プリミティブキック （トライアングルストリップ。頂点カラー、法線なし）
// Param	: 頂点 [c,x,y,z]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripV(u16 *cmd, u8 index) 
{
	// [c,x,y,z]
	IAurRasterizer::VERTEX curr;
	TransformV(&curr, cmd);
	PushStrip(&curr, index, false);
}
//--------------------------------------------------------------------------------------------------
// pushStripVG
// Desc		: プリミティブキック （トライアングルストリップ。頂点カラー、頂点法線）
// Param	: 頂点 [c,x,y,z,nx,ny,nz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripVG(u16 *cmd, u8 index)
{
	// [c,x,y,z,nx,ny,nz]
	IAurRasterizer::VERTEX curr;
	TransformV(&curr, cmd);
	curr.I = LightFactor(&cmd[4]);
	PushStrip(&curr, index, false);
}
//--------------------------------------------------------------------------------------------------
// pushStripVF
// Desc		: プリミティブキック （トライアングルストリップ。面カラー、面法線）
// Param	: 頂点の番号が0、1のとき [x,y,z]。2以降のとき [c,x,y,z,fnx,fny,fnz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripVF(u16 *cmd, u8 index)
{
	IAurRasterizer::VERTEX curr;
	if (index < 2) {
		// 最初の2頂点は座標だけ。色は、あとの頂点の面カラーが三角形全体に使われる 
		const u16 w[4] = { 0, cmd[0], cmd[1], cmd[2] };
		TransformV(&curr, w);
	}
	else {
		// [c,x,y,z,fnx,fny,fnz]
		TransformV(&curr, cmd);
		curr.I = LightFactor(&cmd[4]);
	}
	PushStrip(&curr, index, true);
}
//--------------------------------------------------------------------------------------------------
// pushStripT
// Desc		: プリミティブキック （トライアングルストリップ。テクスチャ、法線なし）
// Param	: 頂点 [u,v,x,y,z]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripT(u16 *cmd, u8 index)
{
	IAurRasterizer::VERTEX curr;
	TransformT(&curr, cmd);
	PushStrip(&curr, index, false);
}
//--------------------------------------------------------------------------------------------------
// pushStripTG
// Desc		: プリミティブキック （トライアングルストリップ。テクスチャ、頂点法線）
// Param	: 頂点 [u,v,x,y,z,nx,ny,nz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripTG(u16 *cmd, u8 index)
{
	IAurRasterizer::VERTEX curr;
	TransformT(&curr, cmd);
	curr.I = LightFactor(&cmd[5]);
	PushStrip(&curr, index, false);
}
//--------------------------------------------------------------------------------------------------
// pushStripTF
// Desc		: プリミティブキック （トライアングルストリップ。テクスチャ、面法線）
// Param	: 頂点の番号が0、1のとき [u,v,x,y,z]。2以降のとき [u,v,x,y,z,fnx,fny,fnz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripTF(u16 *cmd, u8 index)
{
	IAurRasterizer::VERTEX curr;
	TransformT(&curr, cmd);
	if (index >= 2) {
		// 面法線は、三角形の最後の頂点に付いている 
		curr.I = LightFactor(&cmd[5]);
	}
	PushStrip(&curr, index, true);
}
//--------------------------------------------------------------------------------------------------
// pushStripD
// Desc		: プリミティブキック （トライアングルストリップ。デフォルトカラー、法線なし）
// Param	: 頂点 [x,y,z]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripD(u16 *cmd, u8 index)
{
	// [x,y,z]
	IAurRasterizer::VERTEX curr;
	TransformD(&curr, cmd);
	PushStrip(&curr, index, false);
}
//--------------------------------------------------------------------------------------------------
// pushStripDG
// Desc		: プリミティブキック （トライアングルストリップ。デフォルトカラー、頂点法線）
// Param	: 頂点 [x,y,z,nx,ny,nz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripDG(u16 *cmd, u8 index)
{
	// [x,y,z,nx,ny,nz]
	IAurRasterizer::VERTEX curr;
	TransformD(&curr, cmd);
	curr.I = LightFactor(&cmd[3]);
	PushStrip(&curr, index, false);
}
//--------------------------------------------------------------------------------------------------
// pushStripDF
// Desc		: プリミティブキック （トライアングルストリップ。デフォルトカラー、面法線）
// Param	: 頂点の番号が0、1のとき [x,y,z]。2以降のとき [x,y,z,fnx,fny,fnz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripDF(u16 *cmd, u8 index)
{
	// 最初の2頂点は[x,y,z]。2以降は[x,y,z,fnx,fny,fnz]
	IAurRasterizer::VERTEX curr;
	TransformD(&curr, cmd);
	if (index >= 2) {
		// 面法線は、三角形の最後の頂点に付いている 
		curr.I = LightFactor(&cmd[3]);
	}
	PushStrip(&curr, index, true);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleV
// Desc		: プリミティブキック （トライアングルリスト。頂点カラー、法線なし）
// Param	: 三角形 [c,x,y,z] x3
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleV(u16 *cmd)
{
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformV(&v[i], &cmd[i * 4]);
	}

	// ラスタライザに投げる 
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleVG
// Desc		: プリミティブキック （トライアングルリスト。頂点カラー、頂点法線）
// Param	: 三角形 [c,x,y,z,nx,ny,nz] x3
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleVG(u16 *cmd)
{
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformV(&v[i], &cmd[i * 7]);
		v[i].I = LightFactor(&cmd[i * 7 + 4]);
	}

	// ラスタライザに投げる 
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleVF
// Desc		: プリミティブキック （トライアングルリスト。面カラー、面法線）
// Param	: 三角形 [x,y,z][x,y,z][c][x,y,z][fnx,fny,fnz]
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleVF(u16 *cmd)
{
	// 面の色は、3頂点とも同じ 
	const u16 facetColor = cmd[6];
	const u16 w[3][4] = {
		{ facetColor, cmd[0], cmd[1], cmd[2] },
		{ facetColor, cmd[3], cmd[4], cmd[5] },
		{ facetColor, cmd[7], cmd[8], cmd[9] },
	};
	// 面法線（cmd[10..12]）から求めた倍率を、3頂点に使う（フラットシェーディング）
	const u16 light = LightFactor(&cmd[10]);
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformV(&v[i], w[i]);
		v[i].I = light;
	}

	// ラスタライザに投げる 
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleT
// Desc		: プリミティブキック （トライアングルリスト。テクスチャ、法線なし）
// Param	: 三角形 [u,v,x,y,z] x3
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleT(u16 *cmd)
{
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformT(&v[i], &cmd[i * 5]);
	}
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleTG
// Desc		: プリミティブキック （トライアングルリスト。テクスチャ、頂点法線）
// Param	: 三角形 [u,v,x,y,z,nx,ny,nz] x3
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleTG(u16 *cmd)
{
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformT(&v[i], &cmd[i * 8]);
		v[i].I = LightFactor(&cmd[i * 8 + 5]);
	}
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleTF
// Desc		: プリミティブキック （トライアングルリスト。テクスチャ、面法線）
// Param	: 三角形 [u,v,x,y,z] x3、[fnx,fny,fnz]
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleTF(u16 *cmd)
{
	// 面法線（cmd[15..17]）から求めた倍率を、3頂点に使う（フラットシェーディング）
	const u16 light = LightFactor(&cmd[15]);
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformT(&v[i], &cmd[i * 5]);
		v[i].I = light;
	}
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleD
// Desc		: プリミティブキック （トライアングルリスト。デフォルトカラー、法線なし）
// Param	: 三角形 [x,y,z] x3
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleD(u16 *cmd)
{
	// [x,y,z] x3
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformD(&v[i], &cmd[i * 3]);
	}
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleDG
// Desc		: プリミティブキック （トライアングルリスト。デフォルトカラー、頂点法線）
// Param	: 三角形 [x,y,z,nx,ny,nz] x3
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleDG(u16 *cmd)
{
	// [x,y,z,nx,ny,nz] x3
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformD(&v[i], &cmd[i * 6]);
		v[i].I = LightFactor(&cmd[i * 6 + 3]);
	}
	KickTriangle(v);
}
//--------------------------------------------------------------------------------------------------
// pushTriangleDF
// Desc		: プリミティブキック （トライアングルリスト。デフォルトカラー、面法線）
// Param	: 三角形 [x,y,z][x,y,z][x,y,z][fnx,fny,fnz]
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleDF(u16 *cmd)
{
	// [x,y,z] x3、[fnx,fny,fnz]。面法線から求めた倍率を、3頂点に使う（フラットシェーディング）
	const u16 light = LightFactor(&cmd[9]);
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		TransformD(&v[i], &cmd[i * 3]);
		v[i].I = light;
	}
	KickTriangle(v);	
}
//--------------------------------------------------------------------------------------------------
// pushPolyline
// Desc		: プリミティブキック （ポリライン）。頂点を1つ受け取り、2つ目以降は、直前の頂点との線分をキックする 
// Param	: オプション 
//			: 頂点 
//			:   0x0 [c,x,y,z]
//			:   0x1 [c,x,y,z,nx,ny,nz]
//			:   0x2 頂点の番号が0のとき [x,y,z]。1以降のとき [c,x,y,z,fnx,fny,fnz]
//			:   0x8 [x,y,z]
//			:   0x9 [x,y,z,nx,ny,nz]
//			:   0xa 頂点の番号が0のとき [x,y,z]。1以降のとき [x,y,z,fnx,fny,fnz]
//			: 頂点の番号 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushPolyline(u8 option, u16 *cmd, u8 index)
{
	IAurRasterizer::VERTEX curr;
	bool facet = false;
	bool hasNormal = false;
	bool back = false;
	switch (option) {
	case 0x0:
		TransformV(&curr, cmd);
		break;
	case 0x1:
		TransformV(&curr, cmd);
		curr.I = LightFactor(&cmd[4], &back);
		hasNormal = true;
		break;
	case 0x2:
		facet = true;
		hasNormal = true;
		if (index < 1) {
			// 最初の頂点は座標だけ。色と法線は、2頂点目に付く 
			const u16 w[4] = { 0, cmd[0], cmd[1], cmd[2] };
			TransformV(&curr, w);
		}
		else {
			TransformV(&curr, cmd);
			curr.I = LightFactor(&cmd[4], &back);
		}
		break;
	case 0x8:
		TransformD(&curr, cmd);
		break;
	case 0x9:
		TransformD(&curr, cmd);
		curr.I = LightFactor(&cmd[3], &back);
		hasNormal = true;
		break;
	case 0xa:
		facet = true;
		hasNormal = true;
		TransformD(&curr, cmd);
		if (index >= 1) {
			curr.I = LightFactor(&cmd[3], &back);
		}
		break;
	default:
		return;
	}
	PushPolyline(&curr, index, facet, hasNormal, back);
}
//--------------------------------------------------------------------------------------------------
// pushLine
// Desc		: プリミティブキック （ラインリスト）。線分1本 
// Param	: オプション 
//			: 線分 
//			:   0x0 [c,x,y,z] x2
//			:   0x1 [c,x,y,z,nx,ny,nz] x2
//			:   0x2 [x,y,z][c][x,y,z][fnx,fny,fnz]
//			:   0x8 [x,y,z] x2
//			:   0x9 [x,y,z,nx,ny,nz] x2
//			:   0xa [x,y,z][x,y,z][fnx,fny,fnz]
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushLine(u8 option, u16 *cmd)
{
	IAurRasterizer::VERTEX v[2];
	bool hasNormal = false;
	bool back[2] = { false, false };
	switch (option) {
	case 0x0:
		for (s32 i = 0; i < 2; i++) {
			TransformV(&v[i], &cmd[i * 4]);
		}
		break;
	case 0x1:
		hasNormal = true;
		for (s32 i = 0; i < 2; i++) {
			TransformV(&v[i], &cmd[i * 7]);
			v[i].I = LightFactor(&cmd[i * 7 + 4], &back[i]);
		}
		break;
	case 0x2:
	{
		// 面の色は、2頂点とも同じ。面法線から求めた倍率も、2頂点に使う 
		hasNormal = true;
		const u16 facetColor = cmd[3];
		const u16 w[2][4] = {
			{ facetColor, cmd[0], cmd[1], cmd[2] },
			{ facetColor, cmd[4], cmd[5], cmd[6] },
		};
		bool facetBack = false;
		const u16 light = LightFactor(&cmd[7], &facetBack);
		for (s32 i = 0; i < 2; i++) {
			TransformV(&v[i], w[i]);
			v[i].I = light;
			back[i] = facetBack;
		}
		break;
	}
	case 0x8:
		for (s32 i = 0; i < 2; i++) {
			TransformD(&v[i], &cmd[i * 3]);
		}
		break;
	case 0x9:
		hasNormal = true;
		for (s32 i = 0; i < 2; i++) {
			TransformD(&v[i], &cmd[i * 6]);
			v[i].I = LightFactor(&cmd[i * 6 + 3], &back[i]);
		}
		break;
	case 0xa:
	{
		hasNormal = true;
		bool facetBack = false;
		const u16 light = LightFactor(&cmd[6], &facetBack);
		for (s32 i = 0; i < 2; i++) {
			TransformD(&v[i], &cmd[i * 3]);
			v[i].I = light;
			back[i] = facetBack;
		}
		break;
	}
	default:
		return;
	}
	KickLine(v, LineCulled(hasNormal, back[0], back[1]));
}
//--------------------------------------------------------------------------------------------------
// writeReg
// Desc		: option指定で書き込む 
// Param	: option
//			: データ配列（サイズはoption依存） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::writeReg(u8 option, u16 *data)
{
	switch (option) {
	case 0x0: mReg->writeObjectMtx((s16*)data); break;
	case 0x1: mReg->writeNormalMtx((s16*)data); break;
	case 0x2: mReg->writeLight1Vec((s16*)data); break;
	case 0x3: mReg->writeLight2Vec((s16*)data); break;
	case 0x4: mReg->writeLightCoef((s16*)data); break;
	case 0x6: mReg->writeControl(data[0]); break;
	case 0x7: mReg->writeWindowClip((s16*)data); break;
	case 0x8: mReg->writeWindowScaling((s16*)data); break;
	case 0x9: mReg->writeMeshPattern(data[0]); break;
	case 0xa: mReg->writeSourceMtx4x4((s16*)data); break;
	case 0xb: mReg->writeSourceMtx6((s16*)data); break;
	case 0xc: mReg->writeUVOffset((s16*)data); break;
	case 0xd: mReg->writeDefaultColor(data[0]); break;
	}
}
//--------------------------------------------------------------------------------------------------
// writeRegAddr
// Desc		: アドレス指定で書き込む 
// Param	: アドレス 
//			: データ
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::writeRegAddr(u16 addr, u16 data)
{
	mReg->setReg((u8)addr, data);
}
//--------------------------------------------------------------------------------------------------
// readReg
// Desc		: otpionのレジスタ尾を読み出す 
// Param	: option
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::readReg(u8 option)
{
	// TEにはoption指定で読み出すコマンドはない 
	// NOP
}
//--------------------------------------------------------------------------------------------------
// readRegAddr
// Desc		: アドレス指定で書き込む 
// Param	: アドレス 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::readRegAddr(u16 addr)
{
	mBus->onResult(C6273_REG_RDBK, mReg->getReg(addr));
}
//--------------------------------------------------------------------------------------------------
// matrixOp
// Desc		: 行列演算 
// Param	: 演算の種類 
//			: 入力行列 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::matrixOp(u8 kind, s16 *m)
{
	// 単体の行列演算コマンドの時間。演算器は、種類ごとの演算回数で決まる 
	switch (kind) {
	case C6273_ICMD_DISPATCH_KIND_MTXOP_4x4_1015:
	case C6273_ICMD_DISPATCH_KIND_MTXOP_4x4_187:
		mBus->onCost(CmdCostKind::TE, C6273_CLK_MTXOP_4X4);
		break;
	case C6273_ICMD_DISPATCH_KIND_MTXOP_3x3_1015:
	case C6273_ICMD_DISPATCH_KIND_MTXOP_3x3_187:
		mBus->onCost(CmdCostKind::TE, C6273_CLK_MTXOP_3X3);
		break;
	case C6273_ICMD_DISPATCH_KIND_MTXOP_3x1_1015:
		mBus->onCost(CmdCostKind::TE, C6273_CLK_MTXOP_3X1);
		break;
	}
	mCop->matrixOp(kind, m);
}
//--------------------------------------------------------------------------------------------------
// matrixCopy
// Desc		: 行列コピー 
// Param	: コピーの種類 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::matrixCopy(u8 kind)
{
	mCop->matrixCopy(kind);

	// Result registerへ行き先があるコピーは、CPUから読めるResult register[0..15]へ反映する 
	if ((kind == C6273_ICMD_DISPATCH_KIND_MTXCP_DR) || (kind == C6273_ICMD_DISPATCH_KIND_MTXCP_SR)) {
		const s16 *r = mCop->result();
		for (u8 i = 0; i < 16; i++) {
			mBus->onResult((u8)(C6273_REG_RES0 + i), (u16)r[i]);
		}
	}
}
//--------------------------------------------------------------------------------------------------
// vertextest
// Desc		: 頂点配列をビュー座標系へ変換し、最大値、最小値をsource matrix[0..5]へ返す。
//			: source matrix[0..2]=X,Y,Z最大値、[3..5]=X,Y,Z最小値（1.8.7）。
//			: 比較の初期値は、あらかじめsource matrix[0..5]に書いてある値 
// Param	: 頂点配列（モデル座標 1.0.15） 
//			: データ数（xyzばらばら） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::vertextest(s16 *vertices, u16 num)
{
	// 初期値 
	s16 result[6];
	mReg->readSourceMtx6(result);

	for (s32 i = 0; i + 2 < (s32)num; i += 3) {
		// CAUTION: 変換にどの行列を使うかは、マニュアルに記述がない。
		//          object matrixは、描画の頂点変換に使う行列で、Mobj = Mp・Mwv・Mmw（射影まで含む）。
		//          ワールド座標系はハードウェアにないため、モデル座標系から透視変換の手前までが
		//          Mwv・Mmwにあたる。用途が違う。
		//          Vertex testは、ビュー座標系のバウンディングボックスを求めるため、
		//          matrix opで作ったdestination matrix（ビュー行列）で変換するとした。
		//          ビュー座標系なので透視除算はしない。source matrixは結果の置き場なので使えない 
		VEC3 in = { vertices[i], vertices[i + 1], vertices[i + 2] };
		VEC3 xyz;
		mCop->transformVertexDest(xyz, in);

		for (s32 k = 0; k < 3; k++) {
			s16 v = xyz[k];
			// 最大 
			if (v > result[k]) {
				result[k] = v;
			}
			// 最小 
			if (v < result[3 + k]) {
				result[3 + k] = v;
			}
		}
	}
	mReg->writeSourceMtx6(result);
}
//--------------------------------------------------------------------------------------------------
// syncTE
// Desc		: TE sync割り込みを発生させる 
// Param	: なし 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::syncTE()
{
	mBus->onIrqRequest(C6273_INT_TESYNC);
}

//--------------------------------------------------------------------------------------------------
// private
//--------------------------------------------------------------------------------------------------
// LightFactor
// Desc		: 法線から明るさの倍率を求める 
// Param	: 法線 [x,y,z]（モデル座標系。1.0.15）
//			: 出力。法線がビュー座標系で裏向き（Zが負。NNFで反転する前）か。ラインの背面カリングに使う。
//			: nullptrなら求めない 
// Return	: 倍率（1.0.15）。ライト計算を行わないときはC62EMU_AUR_LIGHT_NONE 
//--------------------------------------------------------------------------------------------------
u16 TE::LightFactor(const u16 *normal, bool *backFacing)
{
	// CAUTION	: 法線のZがちょうど0のときは、表向き（+Z）として扱う（マニュアルに記述がない）
	
	// ライト計算は、I-Cカラーモードで、LTEN=1のときだけ行う。
	// ラインの背面カリングのために向きだけが必要なときは、ライト計算をしなくても法線を変換する 
	const u16 mask = C6273_TE_CR_LTEN | C6273_TE_CR_ICM;
	u16 cr = mReg->readControl();
	const bool lighting = ((cr & mask) == mask);
	if (!lighting && (backFacing == nullptr)) {
		return (C62EMU_AUR_LIGHT_NONE);
	}

	// ノーマルマトリクスで、ビュー座標系へ 
	VEC3 n = { (s16)normal[0], (s16)normal[1], (s16)normal[2] };
	VEC3 nv;
	mCop->transformNormal(nv, n);
	if (backFacing != nullptr) {
		*backFacing = (nv[2] < 0);
	}
	if (!lighting) {
		return (C62EMU_AUR_LIGHT_NONE);
	}

	// NNF=1のとき、ビュー座標系でZ方向が負の法線を反転する。
	// BCE=1で裏向きの三角形は、ラスタライザが捨てるので、ここでは区別しない（マニュアル 3.6.8.6 注1）。
	// -1.0（-0x8000）は、反転が表せないので+1.0（0x7fff）にする 
	if (((cr & C6273_TE_CR_NNF) != 0) && (nv[2] < 0)) {
		for (s32 i = 0; i < 3; i++) {
			nv[i] = (nv[i] == -0x8000) ? (s16)0x7fff : (s16)-nv[i];
		}
	}
	return (mLight->lighting(nv, (cr & C6273_TE_CR_SPEN) != 0));
}
//--------------------------------------------------------------------------------------------------
// PushStrip
// Desc		: ストリップの頂点を1つ受け取り、三角形ができたらラスタライザに投げる 
// Param	: 変換済みの頂点 
//			: 頂点の番号 
//			: 真=面カラー（最後の頂点の色を三角形の3頂点に使う）
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::PushStrip(const IAurRasterizer::VERTEX *curr, u8 index, bool facetColor)
{
	if (index < 2) {
		mStrip[index] = *curr;
		return;
	}

	// 三角形 = index - 2
	// 偶数と奇数で回転方向が変わる 
	// 偶数=(k,k+1,curr)
	// 奇数=(k+1,k,curr)
	IAurRasterizer::VERTEX tri[3];
	if (((index - 2) & 1) == 0) {
		tri[0] = mStrip[0];
		tri[1] = mStrip[1];
	}
	else {
		tri[0] = mStrip[1];
		tri[1] = mStrip[0];
	}
	tri[2] = *curr;

	// 面カラーと面法線は、三角形の最後の頂点に付いている 
	if (facetColor) {
		tri[0].C = curr->C;
		tri[1].C = curr->C;
		tri[0].I = curr->I;
		tri[1].I = curr->I;
	}

	// ラスタライザに投げる 
	KickTriangle(tri);

	// 頂点をキャッシュする 
	mStrip[0] = mStrip[1];
	mStrip[1] = *curr;
}
//--------------------------------------------------------------------------------------------------
// PushPolyline
// Desc		: ポリラインの頂点を1つ受け取り、2つ目以降は、直前の頂点との線分をラスタライザに投げる 
// Param	: 変換済みの頂点 
//			: 頂点の番号 
//			: 真=面カラー（線分の終点の色と倍率を、線分の2頂点に使う）
//			: 真=法線がある（背面カリングの対象）
//			: 法線がビュー座標系で裏向きか 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::PushPolyline(
	const IAurRasterizer::VERTEX *curr, u8 index, bool facetColor, bool hasNormal, bool back)
{
	if (index == 0) {
		mPolyPrev = *curr;
		mPolyBack = back;
		return;
	}

	IAurRasterizer::VERTEX seg[2] = { mPolyPrev, *curr };
	bool prevBack = mPolyBack;

	// 面カラーと面法線は、線分の終点の頂点に付いている 
	if (facetColor) {
		seg[0].C = curr->C;
		seg[0].I = curr->I;
		prevBack = back;
	}

	KickLine(seg, LineCulled(hasNormal, prevBack, back));

	// 頂点をキャッシュする 
	mPolyPrev = *curr;
	mPolyBack = back;
}
//--------------------------------------------------------------------------------------------------
// LineCulled
// Desc		: ラインの背面カリング。BCE=1のとき、法線を持つラインが対象になる（マニュアル 3.6.8.6）。
//			: NNF=1のときは、裏向きの法線を反転して描くので、捨てない 
// Param	: 真=法線がある 
//			: 端点0、1の法線が、ビュー座標系で裏向き（Zが負）か 
// Return	: 真=捨てる 
// CAUTION	: 2端点の向きが違うときは、描く（両方が裏向きのときだけ捨てる）。
//			: マニュアルに記述がない 
//--------------------------------------------------------------------------------------------------
bool TE::LineCulled(bool hasNormal, bool back0, bool back1)
{
	if (!hasNormal) {
		return (false);
	}
	u16 cr = mReg->readControl();
	if (((cr & C6273_TE_CR_BCE) == 0) || ((cr & C6273_TE_CR_NNF) != 0)) {
		return (false);
	}
	return (back0 && back1);
}
//--------------------------------------------------------------------------------------------------
// TransformV
// Desc		: プリミティブVの座標変換 
// Param	: 出力先 
//			: 入力 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::TransformV(IAurRasterizer::VERTEX *out, const u16 *p)
{
	// 頂点1個の変換にかかる時間。ストリップもリストも、変換する頂点の数だけかかる。
	// SOVF=1（オーバーフローのチェックを行わない）のときは、チェックの分だけ速い（マニュアル）。
	// CAUTION: 速くなる量は、マニュアルに記述がない（「若干」とだけある）。論理領域のチェックの比較を、
	//			正規スクリーン座標系で6回（x、y、zの上下限）、デバイス座標系で4回（x、yの上下限）の
	//			計10回とし、1回を加算と同じ1クロックとして、10クロックとした（C6273_CLK_VERTEX_OVF_CHECK）。
	//			チェックが演算と並列に動くか、1回の比較が何クロックかは不明 
	u32 cost = C6273_CLK_VERTEX;
	if ((mReg->readControl() & C6273_TE_CR_SOVF) != 0) {
		cost -= C6273_CLK_VERTEX_OVF_CHECK;
	}
	mBus->onCost(CmdCostKind::TE, cost);

	VEC3 in = {
		(s16)p[1],
		(s16)p[2],
		(s16)p[3],
	};
	VEC4 xyzw;
	mCop->transformVertex(xyzw, in);

	// 設定 
	out->x = xyzw[0];
	out->y = xyzw[1];
	out->z = xyzw[2];
	out->rw = xyzw[3];	// 1/w (0ならリジェクト） 
	out->u = 0;
	out->v = 0;
	out->I = C62EMU_AUR_LIGHT_NONE;	// ライトなし 
	out->C = p[0];	// 頂点カラー 
	out->tex = 0;
}
//--------------------------------------------------------------------------------------------------
// TransformD
// Desc		: デフォルトカラープリミティブの頂点の座標変換 
// Param	: 出力先 
//			: 入力 [x,y,z]
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::TransformD(IAurRasterizer::VERTEX *out, const u16 *p)
{
	// 色は、TE default color register。そのうちのI成分が、ライト計算時の輝度に使われる 
	const u16 w[4] = {
		(u16)(mReg->readDefaultColor() & 0xfff),
		p[0],
		p[1],
		p[2]
	};
	TransformV(out, w);
}
//--------------------------------------------------------------------------------------------------
// TransformT
// Desc		: テクスチャ付きプリミティブの頂点の座標変換 
// Param	: 出力先 
//			: 入力 [u,v,x,y,z]
// Return	: なし 
// CAUTION	: u、vにはTE uv offset registerを加算し、255を超えたらラップする（下位8bit）。
//			: 色は、TE default color register。そのうちのI成分が、ライト計算時の輝度に使われる 
//--------------------------------------------------------------------------------------------------
void TE::TransformT(IAurRasterizer::VERTEX *out, const u16 *p)
{
	TransformD(out, &p[2]);

	s16 offset[2];
	mReg->readUVOffset(offset);
	out->u = (u16)(((p[0] + offset[0]) & 0xff) << 8);	// 小数部8bit 
	out->v = (u16)(((p[1] + offset[1]) & 0xff) << 8);
	out->tex = 1;
}
//--------------------------------------------------------------------------------------------------
// KickTriangle
// Desc		: 三角形をクリップして、ラスタライザーに飛ばす 
// Param	: 入力 
// Return	: 画素数 
//--------------------------------------------------------------------------------------------------
u32 TE::KickTriangle(const IAurRasterizer::VERTEX *v)
{
	const s16 clip[4] = {
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_LEFT),
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_TOP),
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_RIGHT),
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_BOTTOM),
	};
	const s16 st[4] = {
		(s16)mReg->getReg(C6273_TEADDR_WINSCALE_X),
		(s16)mReg->getReg(C6273_TEADDR_WINTRANS_X),
		(s16)mReg->getReg(C6273_TEADDR_WINSCALE_Y),
		(s16)mReg->getReg(C6273_TEADDR_WINTRANS_Y),
	};
	u16 cr = mReg->getReg(C6273_TEADDR_CTRLREG);
	u16 meshPattern = mReg->readMeshPattern();

	// リジェクトとZクリップ。ラスタライザには、描ける三角形だけを渡す 
	IAurRasterizer::VERTEX tri[C6273_TE_CLIP_TRIANGLE_MAX][3];
	u32 count = mClip->clipTriangle(tri, v, st, cr);
	u32 pixels = 0;
	for (u32 i = 0; i < count; i++) {
		pixels += mRasterizer->drawTriangle(tri[i], clip, st, cr, meshPattern);
	}

	// 段1: ラスタライザは1フラグメント/クロックでピクセルFIFOへ出力する。
	mBus->onCost(CmdCostKind::Raster, pixels * C6273_CLK_RASTER_PIXEL);

	// 段2: PEが処理する画素をピクセルFIFOに積む。
	// 1画素あたりのクロックはPEが自分の設定（Z比較など）と、画素がテクスチャを使うかから決める 
	mPixelFifo->push(pixels, v[0].tex != 0);
	return (pixels);
}
//--------------------------------------------------------------------------------------------------
// KickLine
// Desc		: 線分をクリップして、ラスタライザーに飛ばす。頂点の変換は済んでいるので、その時間は
//			: 呼び出し前に課金されている。ここは、ラスタライズの時間だけを課金する 
// Param	: 入力 
//			: 真=背面カリングで捨てる（ラスタライズの時間はかからない）
// Return	: 画素数 
// CAUTION	: 線分の画素数と時間は、実機の値が不明。三角形と同じ、1画素あたりの定数を使う 
//--------------------------------------------------------------------------------------------------
u32 TE::KickLine(const IAurRasterizer::VERTEX *v, bool culled)
{
	if (culled) {
		return (0);
	}
	const s16 clip[4] = {
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_LEFT),
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_TOP),
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_RIGHT),
		(s16)mReg->getReg(C6273_TEADDR_WINCLIP_BOTTOM),
	};
	const s16 st[4] = {
		(s16)mReg->getReg(C6273_TEADDR_WINSCALE_X),
		(s16)mReg->getReg(C6273_TEADDR_WINTRANS_X),
		(s16)mReg->getReg(C6273_TEADDR_WINSCALE_Y),
		(s16)mReg->getReg(C6273_TEADDR_WINTRANS_Y),
	};
	u16 cr = mReg->getReg(C6273_TEADDR_CTRLREG);
	u16 meshPattern = mReg->readMeshPattern();

	// リジェクトとZクリップ 
	IAurRasterizer::VERTEX seg[2];
	if (!mClip->clipLine(seg, v, st, cr)) {
		return (0);
	}
	u32 pixels = mRasterizer->drawLine(seg, clip, st, cr, meshPattern);

	// 段1、段2は三角形と同じ 
	mBus->onCost(CmdCostKind::Raster, pixels * C6273_CLK_RASTER_PIXEL);
	mPixelFifo->push(pixels, false);
	return (pixels);
}

}	// c6273
}	// c62emu

