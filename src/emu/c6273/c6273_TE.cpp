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
	mCop = new TECopMtx(mReg);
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
// pushStrip
// Desc		: プリミティブキック （トライアングルストリップ）
// Param	: 頂点リスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushStripV(u16 *cmd, u8 index) 
{
	// [c,x,y,z]
	IAurRasterizer::VERTEX curr;
	TransformV(&curr, cmd);

	if (index < 2) {
		mStrip[index] = curr;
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
	tri[2] = curr;

	// ラスタライザに投げる 
	KickTriangle(tri);

	// 頂点をキャッシュする 
	mStrip[0] = mStrip[1];
	mStrip[1] = curr;
	printf("pushStripV\n");
}
void TE::pushStripVG(u16 *cmd, u8 index)
{
}
void TE::pushStripVF(u16 *cmd, u8 index)
{
}
void TE::pushStripT(u16 *cmd, u8 index)
{
}
void TE::pushStripTG(u16 *cmd, u8 index)
{
}
void TE::pushStripTF(u16 *cmd, u8 index)
{
}
void TE::pushStripD(u16 *cmd, u8 index)
{
}
void TE::pushStripDG(u16 *cmd, u8 index)
{
}
void TE::pushStripDF(u16 *cmd, u8 index)
{
}
//--------------------------------------------------------------------------------------------------
// pushTriangle
// Desc		: プリミティブキック （トライアングルリスト）
// Param	: 頂点リスト 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::pushTriangleV(u16 *cmd)
{
	// [c,x,y,z] x3
	IAurRasterizer::VERTEX v[3];
	for (s32 i = 0; i < 3; i++) {
		const u16 *p = &cmd[i * 4];
		TransformV(&v[i], p);
		printf("[%d]:%x,%x,%x,%x <= %x,%x,%x\n",
			i, v[i].x, v[i].y, v[i].z, v[i].rw, p[0], p[1], p[2]);
	}

	// ラスタライザに投げる 
	KickTriangle(v);
}
void TE::pushTriangleVG(u16 *cmd)
{
}
void TE::pushTriangleVF(u16 *cmd)
{
}
void TE::pushTriangleT(u16 *cmd)
{
}
void TE::pushTriangleTG(u16 *cmd)
{
}
void TE::pushTriangleTF(u16 *cmd)
{
}
void TE::pushTriangleD(u16 *cmd)
{
}
void TE::pushTriangleDG(u16 *cmd)
{
}
void TE::pushTriangleDF(u16 *cmd)
{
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
	/*
	if (option == 0) {
		for (int i = 0; i < 4; i++) {
			printf("%x,%x,%x,%x\n", 
				data[i * 4 + 0],
				data[i * 4 + 1],
				data[i * 4 + 2],
				data[i * 4 + 3]);
		}
	}
	*/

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
}
//--------------------------------------------------------------------------------------------------
// vertextest
// Desc		: 頂点配列のバウンディングボックスデータをsource matrix[6]に返す 
// Param	: 頂点配列 
//			: データ数（xyzばらばら） 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::vertextest(s16 *vertices, u16 num)
{
	VEC3 verts[256];
	u32 n = 0;
	for (s32 i = 0; i < (s32)num; i += 3) {
		verts[n][0] = vertices[0];
		verts[n][1] = vertices[1];
		verts[n][2] = vertices[2];
		vertices += 3;
		n++;
	}

	s16 result[6] = {
		verts[0][0], verts[0][1], verts[0][2],
		verts[0][0], verts[0][1], verts[0][2],
	};


	// 探す 
	for (s32 i = 0; i < (s32)n; i++) {
		VEC3 v = { verts[i][0], verts[i][1], verts[i][2] };

		// 最小 xyz
		if (v[0] < result[0]) {
			result[0] = v[0];
		}
		if (v[1] < result[1]) {
			result[1] = v[1];
		}
		if (v[2] < result[2]) {
			result[2] = v[2];
		}

		// 最大 xyz
		if (v[0] > result[3]) {
			result[3] = v[0];
		}
		if (v[1] > result[4]) {
			result[4] = v[1];
		}
		if (v[2] > result[5]) {
			result[5] = v[2];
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
// TransformV
// Desc		: プリミティブVの座標変換 
// Param	: 出力先 
//			: 入力 
// Return	: なし 
//--------------------------------------------------------------------------------------------------
void TE::TransformV(IAurRasterizer::VERTEX *out, const u16 *p)
{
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
	out->I = 0;		// ライトなし 
	out->C = p[0];	// 頂点カラー 
}
//--------------------------------------------------------------------------------------------------
// KickTriangle
// Desc		: ラスタライザーに三角形を飛ばす 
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
	u32 pixels = mRasterizer->drawTriangle(v, clip, st, cr);

	// 段1: ラスタライザは1フラグメント/クロックでピクセルFIFOへ出力する。
	mBus->onCost(pixels * C6273_CLK_RASTER_PIXEL);

	// 段2: PEが処理する画素をピクセルFIFOに積む。
	// 1画素あたりのクロックはPEが自分の設定（Z比較など）から決める 
	mPixelFifo->push(pixels);
	return (pixels);
}

}	// c6273
}	// c62emu

