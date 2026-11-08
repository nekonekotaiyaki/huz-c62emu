//--------------------------------------------------------------------------------------------------
// File		: c6270_ram.cpp
// Desc		: 7UP 内蔵メモリ 
//--------------------------------------------------------------------------------------------------
#include "c6270_ram.h"

namespace c62emu {
namespace c6270 {

Ram::Ram()
{
	mHistory.resize(1024);
	mHistory.clear();
}
Ram::~Ram()
{
}
void Ram::reset()
{
	mBudget = 0x7fffffff;
	mHistory.clear();
}
void Ram::write(u16 addr, u16 data)
{
	if (isBusy()) {
		return;
	}
	store(addr, data);
	mBudget--;
	mHistory.push_back(((u32)(addr << 16) | data));
}
u16 Ram::read(u16 addr)
{
	if (isBusy()) {
		return (0);
	}
	u16 data = fetch(addr);
	mBudget--;
	return (data);
}

}	// c6270
}	// c62emu

