//--------------------------------------------------------------------------------------------------
// File		: c6273_TE_cop_core.h
// Desc		: AURORA TE 固定小数演算器（オーバーフロー検出なし）
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6273_TE_COP_CORE_H__
#define	__C62EMU_C6273_TE_COP_CORE_H__

#include "common/types.h"

namespace c62emu {
namespace c6273 {

class TECopCore {
public:
	TECopCore();
	virtual ~TECopCore();
	s32 add(s32 a, s32 b);
	s32 sub(s32 a, s32 b);
	s32 mul(s32 a, s32 b);

	s16 output_1015(s32 acc);
	s16 output_187(s32 acc);
};


}	// c6273
}	// c62emu

#endif	// __C62EMU_C6273_TE_COP_CORE_H__
