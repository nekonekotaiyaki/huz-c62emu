//--------------------------------------------------------------------------------------------------
// File		: c6270_ram.h
// Desc		: 7UP 内蔵メモリ 
//--------------------------------------------------------------------------------------------------
#ifndef	__C62EMU_C6270_RAM_H__
#define	__C62EMU_C6270_RAM_H__

#include "common/types.h"
#include <vector>

namespace c62emu {
namespace c6270 {

class Ram {
public:
	Ram();
	virtual ~Ram();

	void reset();
	void write(u16 addr, u16 data);
	u16 read(u16 addr);

	inline u16 fetch(u16 addr) {
		return (mRAM[addr]);
	}
	inline void store(u16 addr, u16 data) {
		mRAM[addr] = data;
	}

	inline void setBudget(s32 budget) {
		mBudget = budget;
	}
	inline bool isBusy() {
		return (mBudget <= 0);
	}

	inline s32 historyCount() {
		return ((s32)mHistory.size());
	}
	inline u32 *history() {
		return (mHistory.data());
	}
	inline void clearHistory() {
		mHistory.clear();
	}

	inline u16 *get() {
		return (&mRAM[0]);
	}
	
private:
	u16	mRAM[65536];
	s32	mBudget;
	std::vector<u32>	mHistory;
};

}	// c6270
}	// c62emu

#endif	// __C62EMU_C6270_RAM_H__

