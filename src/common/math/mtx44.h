//--------------------------------------------------------------------------------------------------
// File		: mtx44.h
// Desc		: 行列  
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_MTX44_H__
#define	__C62EMU_MTX44_H__

#include "mathtypes.h"
#include "vec3.h"
#include "quat.h"

namespace c62emu {

void MTX44_Zero(MTX44 m);
void MTX44_Unit(MTX44 m);
void MTX44_Copy(MTX44 dest, MTX44 src);
void MTX44_Inv(MTX44 dest, const MTX44 src);
void MTX44_Transpose(MTX44 dest, const MTX44 src);
void MTX44_Concat(MTX44 out, const MTX44 a, MTX44 b);
void MTX44_Add(MTX44 out, const MTX44 a, MTX44 b);
void MTX44_Sub(MTX44 out, const MTX44 a, MTX44 b);
void MTX44_Lerp(MTX44 out, const MTX44 a, MTX44 b, float t);
void MTX44_Scaling(MTX44 m, float x, float y, float z);
void MTX44_ScalingVec(MTX44 m, const VEC3 v);
void MTX44_Translation(MTX44 m, float x, float y, float z);
void MTX44_TranslationVec(MTX44 m, const VEC3 v);
void MTX44_RotationX(MTX44 m, float ang);
void MTX44_RotationY(MTX44 m, float ang);
void MTX44_RotationZ(MTX44 m, float ang);
void MTX44_RotationAxisAngle(MTX44 m, const VEC3 axis, float ang);
void MTX44_Ortho(MTX44 m, float w, float h, float zn, float zf);
void MTX44_OrthoOffCenter(MTX44 m, float l, float r, float t, float b, float zn, float zf);
void MTX44_Perspective(MTX44 m, float fovy, float aspect, float zn, float zf);
void MTX44_Lookat(MTX44 m, const VEC3 pos, const VEC3 target, const VEC3 upvec);
void MTX44_TransformVec(VEC3 dest, const MTX44 m, const VEC3 src);

// デバッグ 
void MTX44_Printf(const char *s, const MTX44 m);

}	// c62emu

#endif	// __C62EMU_MTX44_H__

