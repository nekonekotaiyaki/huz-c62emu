//--------------------------------------------------------------------------------------------------
// File		: mtx44.cpp
// Desc		: 4x4行列  
//--------------------------------------------------------------------------------------------------
#include "mtx44.h"
#include <directxmath/DirectXMath.h>
#include <stdio.h>

using namespace DirectX;

namespace c62emu {

static XMMATRIX MTX44Convert(const MTX44 m);
static XMMATRIX MTX44Convert(const MTX44 m) {
	XMMATRIX mm = XMMATRIX(
		XMVectorSet(m[0][0], m[0][1], m[0][2], m[0][3]),
		XMVectorSet(m[1][0], m[1][1], m[1][2], m[1][3]),
		XMVectorSet(m[2][0], m[2][1], m[2][2], m[2][3]),
		XMVectorSet(m[3][0], m[3][1], m[3][2], m[3][3]));
	return (mm);
}

// ゼロクリア   
void MTX44_Zero(MTX44 m)
{
	float *p = &m[0][0];
	for (int i = 0; i < 16; i++) {
		*p = 0.0f;
		p++;
	}
}
// 単位行列 
void MTX44_Unit(MTX44 m)
{
	MTX44_Zero(m);
	m[0][0] = 1.0f;
	m[1][1] = 1.0f;
	m[2][2] = 1.0f;
	m[3][3] = 1.0f;
}
// コピー 
void MTX44_Copy(MTX44 dest, MTX44 src)
{
	float *d = &dest[0][0];
	float *s = &src[0][0];
	for (int i = 0; i < 16; i++) {
		*d++ = *s++;
	}
}
// 逆行列 
void MTX44_Inv(MTX44 dest, const MTX44 src)
{
	XMMATRIX result = XMMatrixInverse(0, MTX44Convert(src));
	XMStoreFloat4x4((XMFLOAT4X4*)dest, result);
}
// 転置行列 
void MTX44_Transpose(MTX44 dest, const MTX44 src)
{
	XMMATRIX result = XMMatrixTranspose(MTX44Convert(src));
	XMStoreFloat4x4((XMFLOAT4X4*)dest, result);
}
// 行列の合成 
void MTX44_Concat(MTX44 out, const MTX44 a, MTX44 b)
{
	XMMATRIX ma = MTX44Convert(a);
	XMMATRIX mb = MTX44Convert(b);
	//XMMATRIX result = XMMatrixMultiply(ma, mb);
	XMMATRIX result = XMMatrixMultiply(mb, ma);
	XMStoreFloat4x4((XMFLOAT4X4*)out, result);
}
// 加算 
void MTX44_Add(MTX44 out, const MTX44 a, MTX44 b)
{
	XMMATRIX ma = MTX44Convert(a);
	XMMATRIX mb = MTX44Convert(b);
	XMMATRIX result;
	for (int i = 0; i < 4; i++) {
		result.r[i] = XMVectorAdd(ma.r[i], mb.r[i]);
	}
	XMStoreFloat4x4((XMFLOAT4X4*)out, result);
}
// 減算 
void MTX44_Sub(MTX44 out, const MTX44 a, MTX44 b)
{
	XMMATRIX ma = MTX44Convert(a);
	XMMATRIX mb = MTX44Convert(b);
	XMMATRIX result;
	for (int i = 0; i < 4; i++) {
		result.r[i] = XMVectorSubtract(ma.r[i], mb.r[i]);
	}
	XMStoreFloat4x4((XMFLOAT4X4*)out, result);
}
// 線形補間 
void MTX44_Lerp(MTX44 out, const MTX44 a, MTX44 b, float t)
{
	XMMATRIX ma = MTX44Convert(a);
	XMMATRIX mb = MTX44Convert(b);
	XMMATRIX result;
	for (int i = 0; i < 4; i++) {
		XMVECTOR d = XMVectorSubtract(mb.r[i], ma.r[i]);
		XMVECTOR s = XMVectorScale(d, t);
		result.r[i] = XMVectorAdd(ma.r[i], s);
	}
	XMStoreFloat4x4((XMFLOAT4X4*)out, result);
}
// スケーリング行列 
void MTX44_Scaling(MTX44 m, float x, float y, float z)
{
	XMMATRIX result = XMMatrixScaling(x, y, z);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
void MTX44_ScalingVec(MTX44 m, const VEC3 v)
{
	XMMATRIX result = XMMatrixScaling(v[0], v[1], v[2]);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// 平行移動行列 
void MTX44_Translation(MTX44 m, float x, float y, float z)
{
	XMMATRIX result = XMMatrixTranslation(x, y, z);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
void MTX44_TranslationVec(MTX44 m, const VEC3 v)
{
	XMMATRIX result = XMMatrixTranslation(v[0], v[1], v[2]);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// オイラー角回転行列X 
void MTX44_RotationX(MTX44 m, float ang)
{
	XMMATRIX result = XMMatrixRotationX(ang);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// オイラー角回転行列Y 
void MTX44_RotationY(MTX44 m, float ang)
{
	XMMATRIX result = XMMatrixRotationY(ang);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// オイラー角回転行列Z 
void MTX44_RotationZ(MTX44 m, float ang)
{
	XMMATRIX result = XMMatrixRotationZ(ang);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// 軸回転行列 
void MTX44_RotationAxisAngle(MTX44 m, const VEC3 axis, float ang)
{
	XMVECTOR a = XMVectorSet(axis[0], axis[1], axis[2], 0.0f);
	XMMATRIX result = XMMatrixRotationAxis(a, ang);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// 正射影行列（右手） 
void MTX44_Ortho(MTX44 m, float w, float h, float zn, float zf)
{
	XMMATRIX result = XMMatrixOrthographicRH(w, h, zn, zf);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// 正射影行列オフセンター（右手） 
void MTX44_OrthoOffCenter(MTX44 m, float l, float r, float t, float b, float zn, float zf)
{
	XMMATRIX result = XMMatrixOrthographicOffCenterRH(l, r, t, b, zn, zf);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// 透視変換行列（右手） 
void MTX44_Perspective(MTX44 m, float fovy, float aspect, float zn, float zf)
{
	XMMATRIX result = XMMatrixPerspectiveFovRH(fovy, aspect, zn, zf);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// ルックアット行列（右手） 
void MTX44_Lookat(MTX44 m, const VEC3 pos, const VEC3 target, const VEC3 upvec)
{
	XMVECTOR vp = XMVectorSet(pos[0], pos[1], pos[2], 0.0f);
	XMVECTOR vt = XMVectorSet(target[0], target[1], target[2], 0.0f);
	XMVECTOR vu = XMVectorSet(upvec[0], upvec[1], upvec[2], 0.0f);
	XMMATRIX result = XMMatrixLookAtRH(vp, vt, vu);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// アフィン変換（dest=m*v）
void MTX44_TransformVec(VEC3 dest, const MTX44 m, const VEC3 src)
{
	XMVECTOR vs = XMVectorSet(src[0], src[1], src[2], 1.0f);
	XMMATRIX mm = MTX44Convert(m);
	XMVECTOR result = XMVector4Transform(vs, mm);
	dest[0] = XMVectorGetX(result);
	dest[1] = XMVectorGetY(result);
	dest[3] = XMVectorGetZ(result);
}

// printf
void MTX44_Printf(const char *s, const MTX44 m)
{
	if (s) {
		printf("mtx44: %s\n", s);
	}
	for (int i = 0; i < 4; i++) {
		printf("%f, %f, %f, %f\n",
			m[i][0],
			m[i][1],
			m[i][2],
			m[i][3]);
	}
}

}	// c62emu
