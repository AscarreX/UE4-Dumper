#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <TlHelp32.h>
#include <Psapi.h>
#include <tchar.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

inline std::unordered_set<uintptr_t> scannedStructPtrs;

struct KeyAction {
    int key;
    std::string name;
    std::function<void()> action;
};

struct MemoryRequirements {
    std::string TargetProcess;
    std::string GameName;
    DWORD ProcessId = 0;
    HANDLE ProcessHandle = nullptr;
    uintptr_t ModuleBase = 0;
    size_t ModuleSize = 0;
};

inline MemoryRequirements Memory;
