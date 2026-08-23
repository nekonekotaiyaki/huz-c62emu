//--------------------------------------------------------------------------------------------------
// File		: vec3.cpp
// Desc		: ベクトル3D
//--------------------------------------------------------------------------------------------------
#include "vec3.h"
#include <directxmath/DirectXMath.h>
#include <stdio.h>

using namespace DirectX;

namespace c62emu {

// ゼロクリア 
void VEC3_Zero(VEC3 v)
{
	VEC3_Set(v, 0.0f, 0.0f, 0.0f);
}
// 代入 
void VEC3_Set(VEC3 v, float x, float y, float z)
{
	v[0] = x;
	v[1] = y;
	v[2] = z;
}
// コピー 
void VEC3_Copy(VEC3 dest, const VEC3 src)
{
	VEC3_Set(dest, src[0], src[1], src[2]);
}
// 単位化 
void VEC3_Norm(VEC3 out, const VEC3 v)
{
	XMVECTOR result = XMVector3Normalize(XMVectorSet(v[0], v[1], v[2], 0.0f));
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}
// 大きさ 
float VEC3_Mag(const VEC3 v)
{
	XMVECTOR result = XMVector3Length(XMVectorSet(v[0], v[1], v[2], 0.0f));
	return (XMVectorGetX(result));
}
// スカラー倍 
void VEC3_MulScalar(VEC3 out, const VEC3 v, float scalar)
{
	XMVECTOR result = XMVectorScale(XMVectorSet(v[0], v[1], v[2], 0.0f), scalar);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}
// 内積 
float VEC3_Dot(const VEC3 a, const VEC3 b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], 0.0f);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], 0.0f);
	XMVECTOR result = XMVector3Dot(va, vb);
	return (XMVectorGetX(result));
}
// 外積 
void VEC3_Cross(VEC3 out, const VEC3 a, const VEC3 b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], 0.0f);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], 0.0f);
	XMVECTOR result = XMVector3Cross(va, vb);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}
// 加算 
void VEC3_Add(VEC3 out, const VEC3 a, const VEC3 b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], 0.0f);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], 0.0f);
	XMVECTOR result = XMVectorAdd(va, vb);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}
// 減算 
void VEC3_Sub(VEC3 out, const VEC3 a, const VEC3 b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], 0.0f);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], 0.0f);
	XMVECTOR result = XMVectorSubtract(va, vb);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}
// 線形補間 
void VEC3_Lerp(VEC3 out, const VEC3 a, const VEC3 b, float t)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], 0.0f);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], 0.0f);
	XMVECTOR result = XMVectorLerp(va, vb, t);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}


// printf
void VEC3_Printf(const char *s, const VEC3 v)
{
	if (s) {
		printf("vec3: %s\n", s);
	}
	printf("%f, %f, %f\n", v[0], v[1], v[2]);
}

}	// c62emu

