//--------------------------------------------------------------------------------------------------
// File		: quat.cpp
// Desc		: 四元数 
//--------------------------------------------------------------------------------------------------
#include "quat.h"
#include <directxmath/DirectXMath.h>
#include <math.h>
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
void QUAT_Zero(QUAT q)
{
	QUAT_Set(q, 0.0f, 0.0f, 0.0f, 0.0f);
}
// 代入 
void QUAT_Set(QUAT q, float x, float y, float z, float w)
{
	q[0] = x;
	q[1] = y;
	q[2] = z;
	q[3] = w;
}
// 単位化 
void QUAT_Unit(QUAT q)
{
	QUAT_Set(q, 0.0f, 0.0f, 0.0f, 1.0f);
}
// コピー 
void QUAT_Copy(QUAT dest, const QUAT src)
{
	QUAT_Set(dest, src[0], src[1], src[2], src[3]);
}
// 正規化 
void QUAT_Norm(QUAT out, const QUAT q)
{
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR result = XMQuaternionNormalize(vq);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 大きさ 
float QUAT_Mag(QUAT q)
{
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR result = XMQuaternionLength(vq);
	return (XMVectorGetX(result));
}
// 共役 (-x,-y,-z,w)
void QUAT_Conj(QUAT out, const QUAT q)
{
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR result = XMQuaternionConjugate(vq);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 逆クォータニオン 
void QUAT_Inv(QUAT out, const QUAT q)
{
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR result = XMQuaternionInverse(vq);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// スカラー倍 
void QUAT_MulScalar(QUAT out, const QUAT q, float scalar)
{
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR result = XMVectorScale(vq, scalar);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 合成 
void QUAT_Concat(QUAT out, const QUAT a, const QUAT b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], a[3]);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], b[3]);
	XMVECTOR result = XMQuaternionMultiply(va, vb);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 加算 
void QUAT_Add(QUAT out, const QUAT a, const QUAT b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], a[3]);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], b[3]);
	XMVECTOR result = XMVectorAdd(va, vb);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 減算  
void QUAT_Sub(QUAT out, const QUAT a, const QUAT b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], a[3]);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], b[3]);
	XMVECTOR result = XMVectorSubtract(va, vb);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 球面線形補間 
void QUAT_Slerp(QUAT out, const QUAT a, const QUAT b, float t)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], a[3]);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], b[3]);
	XMVECTOR result = XMQuaternionSlerp(va, vb, t);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 線形補間 
void QUAT_Lerp(QUAT out, const QUAT a, const QUAT b, float t)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], a[3]);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], b[3]);
	XMVECTOR result = XMVectorLerp(va, vb, t);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 軸回転 
void QUAT_FromAxisAngle(QUAT out, const VEC3 axis, float ang)
{
	XMVECTOR va = XMVectorSet(axis[0], axis[1], axis[2], 0.0f);
	XMVECTOR result = XMQuaternionRotationAxis(va, ang);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 行列回転 
void QUAT_FromMatrix(QUAT out, const MTX44 m)
{
	XMMATRIX mm = MTX44Convert(m);
	XMVECTOR result = XMQuaternionRotationMatrix(mm);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 2ベクトル間 
void QUAT_FromVecs(QUAT out, const VEC3 a, const VEC3 b)
{
	XMVECTOR va = XMVectorSet(a[0], a[1], a[2], 0.0f);
	XMVECTOR vb = XMVectorSet(b[0], b[1], b[2], 0.0f);
	XMVECTOR na = XMVector3Normalize(va);
	XMVECTOR nb = XMVector3Normalize(vb);
	XMVECTOR norm = XMVector3Cross(na, nb);
	float dot = XMVectorGetX(XMVector3Dot(na, nb));
	float angle = acosf(dot);
	XMVECTOR result = XMQuaternionRotationAxis(norm, angle);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
	out[3] = XMVectorGetW(result);
}
// 軸と回転角を求める 
void QUAT_ToAxisAngle(VEC3 axis, float *ang, const QUAT q)
{
	float ac = acosf(q[3]);
	float tw = ac * 2.0f;
	float s = sinf(ac);
	if (fabsf(s) < 0.0001f) {
		axis[0] = 1.0f;
		axis[1] = 0.0f;
		axis[2] = 0.0f;
	}
	else {
		s = 1.0f / s;
		axis[0] = q[0] * s;
		axis[1] = q[1] * s;
		axis[2] = q[2] * s;
	}
	*ang = tw;
}
// 行列を求める 
void QUAT_ToMatrix(MTX44 m, const QUAT q)
{
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMMATRIX result = XMMatrixRotationQuaternion(vq);
	XMStoreFloat4x4((XMFLOAT4X4*)m, result);
}
// ベクトルの回転 
void QUAT_TransformVec(VEC3 out, const VEC3 v, const QUAT q)
{
	XMVECTOR vp = XMVectorSet(v[0], v[1], v[2], 0.0f);
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR result = XMVector3Rotate(vp, vq);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}
// ベクトルの逆回転 
void QUAT_TransformVecRev(VEC3 out, const VEC3 v, const QUAT q)
{
	XMVECTOR vp = XMVectorSet(v[0], v[1], v[2], 0.0f);
	XMVECTOR vq = XMVectorSet(q[0], q[1], q[2], q[3]);
	XMVECTOR qr = XMQuaternionConjugate(vq);
	XMVECTOR result = XMVector3Rotate(vp, qr);
	out[0] = XMVectorGetX(result);
	out[1] = XMVectorGetY(result);
	out[2] = XMVectorGetZ(result);
}

// printf
void QUAT_Printf(const char *s, const QUAT q)
{
	if (s) {
		printf("quat: %s\n", s);
	}
	printf("%f, %f, %f, %f\n", q[0], q[1], q[2], q[3]);
}

}	// c62emu

