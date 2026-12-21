#pragma once
namespace pl::memory {
enum class HookPriority:int { Highest=0, High=100, Normal=200, Low=300, Lowest=400 };
int hook(void*,void*,void**,HookPriority=HookPriority::Normal);
bool unhook(void*,void*);
}
