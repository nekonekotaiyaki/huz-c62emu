//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_cop_light.h
// Desc		: AURORA TE ライト演算ユニット（コプロセッサ上位層）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_COP_LIGHT_H__
#define	__C62EMU_C6273_TE_COP_LIGHT_H__

#include "common/types.h"
#include "c6273_TE_reg.h"
#include "c6273_TE_cop_core.h"
#include "c6273_TE_cop_mtx.h"

namespace c62emu {
namespace c6273 {

class TECopLight {
public:
	TECopLight(TERegister *r, TECopCore *core);
	virtual ~TECopLight();
	
	u16 lighting(const VEC3 normal, bool specular);

private:
	s32 Dot(const VEC3 a, const VEC3 b);
	s32 Specular(const VEC3 n, const VEC3 l);

	TERegister	*mReg;
	TECopCore	*mCore;
};


}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_COP_LIGHT_H__

