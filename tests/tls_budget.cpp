#include "../src/tls_budget.h"
using namespace tlsBudget;
constexpr size_t K=1024;
static_assert(slots(false,160*K,80*K,4096*K)==1);
static_assert(slots(true,160*K,80*K,0)==1);
static_assert(slots(true,160*K,20*K,4096*K)==1);
static_assert(slots(true,80*K,40*K,4096*K)==1);
static_assert(slots(true,96*K,40*K,4096*K)==2);
static_assert(slots(true,112*K,40*K,4096*K)==5);
static_assert(record(1,16717)&&record(1,16384));
static_assert(!record(1,4096)&&!record(1,32768)&&!record(2,8192));
int main(){}
