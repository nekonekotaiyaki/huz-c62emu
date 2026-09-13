
// File		: vec3.h
// Desc		: ベクトル3D
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_VEC3D_H__
#define	__C62EMU_VEC3D_H__

#include "mathtypes.h"

namespace c62emu {

void VEC3_Zero(VEC3 v);
void VEC3_Set(VEC3 v, float x, float y, float z);
void VEC3_Copy(VEC3 dest, const VEC3 src);
void VEC3_Norm(VEC3 out, const VEC3 v);
float VEC3_Mag(const VEC3 v);
void VEC3_MulScalar(VEC3 out, const VEC3 v, float scalar);
float VEC3_Dot(const VEC3 a, const VEC3 b);
void VEC3_Cross(VEC3 out, const VEC3 a, const VEC3 b);
void VEC3_Add(VEC3 out, const VEC3 a, const VEC3 b);
void VEC3_Sub(VEC3 out, const VEC3 a, const VEC3 b);
void VEC3_Lerp(VEC3 out, const VEC3 a, const VEC3 b, float t);
void VEC3_Printf(const char *s, const VEC3 v);

}	// c62emu

#endif	// __C62EMU_VEC3D_H__
