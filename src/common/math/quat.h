//--------------------------------------------------------------------------------------------------
// File		: quat.h
// Desc		: 四元数 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_QUAT_H__
#define	__C62EMU_QUAT_H__

#include "mathtypes.h"
#include "vec3.h"
#include "mtx44.h"

namespace c62emu {

void QUAT_Zero(QUAT q);
void QUAT_Set(QUAT q, float x, float y, float z, float w);
void QUAT_Unit(QUAT q);
void QUAT_Copy(QUAT dest, const QUAT src);
void QUAT_Norm(QUAT out, const QUAT q);
float QUAT_Mag(QUAT q);
void QUAT_Conj(QUAT out, const QUAT q);
void QUAT_Inv(QUAT out, const QUAT q);
void QUAT_MulScalar(QUAT out, const QUAT q, float scalar);
void QUAT_Concat(QUAT out, const QUAT a, const QUAT b);
void QUAT_Add(QUAT out, const QUAT a, const QUAT b);
void QUAT_Sub(QUAT out, const QUAT a, const QUAT b);
void QUAT_Slerp(QUAT out, const QUAT a, const QUAT b, float t);
void QUAT_Lerp(QUAT out, const QUAT a, const QUAT b, float t);
void QUAT_FromAxisAngle(QUAT out, const VEC3 axis, float ang);
void QUAT_FromMatrix(QUAT out, const MTX44 m);
void QUAT_FromVecs(QUAT out, const VEC3 a, const VEC3 b);
void QUAT_ToAxisAngle(VEC3 axis, float *ang, const QUAT q);
void QUAT_ToMatrix(MTX44 m, const QUAT q);
void QUAT_TransformVec(VEC3 out, const VEC3 v, const QUAT q);
void QUAT_TransformVecRev(VEC3 out, const VEC3 v, const QUAT q);
void QUAT_Printf(const char *s, const QUAT q);

}	// c62emu

#endif	// __C62EMU_QUAT_H__

