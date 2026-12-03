#pragma once

#include "Offsets.h"

using CustomReadMemoryFn = bool(*)(uintptr_t address, void* outBuffer, size_t size);
inline CustomReadMemoryFn g_CustomReadMemory = nullptr;

inline bool IsCanonicalUserAddress(uintptr_t addr) {
#if defined(_WIN64)
    return addr >= 0x10000ULL && addr <= 0x7FFFFFFFFFFFULL;
#else
    return addr >= 0x10000UL && addr <= 0x7FFFFFFFUL;
#endif
}

inline std::string WideToUtf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return "";
    int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return "";
    std::string out(static_cast<size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

inline bool EndsWithInsensitive(const std::string& str, const std::string& suffix) {
    if (str.size() < suffix.size()) return false;
    return _stricmp(str.c_str() + (str.size() - suffix.size()), suffix.c_str()) == 0;
}

inline bool ContainsInsensitive(const std::string& str, const std::string& sub) {
    if (sub.empty()) return true;
    auto it = std::search(
        str.begin(), str.end(),
        sub.begin(), sub.end(),
        [](char a, char b) {
            return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
        });
    return it != str.end();
}

inline int GetProcessID(const std::string& TargetProcess = Memory.TargetProcess) {
    int pid = 0;
    int threadCount = 0;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) {
        return 0;
    }

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(PROCESSENTRY32W);
    if (Process32FirstW(hSnap, &pe)) {
        do {
            std::string exeName = WideToUtf8(pe.szExeFile);
            if (_stricmp(exeName.c_str(), TargetProcess.c_str()) == 0) {
                if (static_cast<int>(pe.cntThreads) > threadCount) {
                    threadCount = static_cast<int>(pe.cntThreads);
                    pid = static_cast<int>(pe.th32ProcessID);
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);
    return pid;
}

inline uintptr_t GetBaseAddress(const std::string& TargetProcess = Memory.TargetProcess, DWORD ProcessId = Memory.ProcessId, size_t* outModuleSize = nullptr) {
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, ProcessId);
    if (hSnap != INVALID_HANDLE_VALUE) {
        MODULEENTRY32W modEntry{};
        modEntry.dwSize = sizeof(modEntry);
        if (Module32FirstW(hSnap, &modEntry)) {
            do {
                std::string modName = WideToUtf8(modEntry.szModule);
                if (_stricmp(modName.c_str(), TargetProcess.c_str()) == 0) {
                    if (outModuleSize) {
                        *outModuleSize = static_cast<size_t>(modEntry.modBaseSize);
                    }
                    CloseHandle(hSnap);
                    return reinterpret_cast<uintptr_t>(modEntry.modBaseAddr);
                }
            } while (Module32NextW(hSnap, &modEntry));
        }
        CloseHandle(hSnap);
    }
    return 0;
}

inline std::string DeriveGameName(const std::string& exeName) {
    std::string name = exeName;
    auto dot = name.find_last_of('.');
    if (dot != std::string::npos) {
        name = name.substr(0, dot);
    }
    const std::vector<std::string> suffixes = {
        "Steam-Win64-Shipping", "-Win64-Shipping", "-WinGDK-Shipping", "-Win32-Shipping",
        "-Win64-Test", "-Win64-Development"
    };
    for (const auto& sfx : suffixes) {
        if (name.size() > sfx.size() && _stricmp(name.c_str() + (name.size() - sfx.size()), sfx.c_str()) == 0) {
            name = name.substr(0, name.size() - sfx.size());
            break;
        }
    }
    return name.empty() ? "UnrealGame" : name;
}

struct UnrealProcessCandidate {
    DWORD Pid = 0;
    HWND Window = nullptr;
    std::string ExeName;
    std::string WindowTitle;
    std::string WindowClass;
    int Score = 0;
};

inline bool IsExcludedHelperExe(const std::string& exeName) {
    static const char* excluded[] = {
        "CrashReportClient.exe",
        "UnrealCEFSubProcess.exe",
        "EpicWebHelper.exe",
        "UE4PrereqSetup_x64.exe",
        "UEPrereqSetup_x64.exe",
        "EasyAntiCheat_EOS.exe"
    };
    for (const char* ex : excluded) {
        if (_stricmp(exeName.c_str(), ex) == 0) return true;
    }
    return false;
}

inline bool ProbeProcessForUnrealSignature(DWORD pid, const std::string& exeName) {
    HANDLE hProc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!hProc || hProc == INVALID_HANDLE_VALUE) return false;

    size_t modSize = 0;
    uintptr_t modBase = GetBaseAddress(exeName, pid, &modSize);
    if (!modBase) {
        CloseHandle(hProc);
        return false;
    }

    IMAGE_DOS_HEADER dos{};
    SIZE_T read = 0;
    if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(modBase), &dos, sizeof(dos), &read) || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        CloseHandle(hProc);
        return false;
    }

    IMAGE_NT_HEADERS nt{};
    if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(modBase + dos.e_lfanew), &nt, sizeof(nt), &read) || nt.Signature != IMAGE_NT_SIGNATURE) {
        CloseHandle(hProc);
        return false;
    }

    WORD numSecs = nt.FileHeader.NumberOfSections;
    if (numSecs == 0 || numSecs > 64) {
        CloseHandle(hProc);
        return false;
    }

    uintptr_t secAddr = modBase + dos.e_lfanew + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) + nt.FileHeader.SizeOfOptionalHeader;
    std::vector<IMAGE_SECTION_HEADER> secs(numSecs);
    if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(secAddr), secs.data(), numSecs * sizeof(IMAGE_SECTION_HEADER), &read)) {
        CloseHandle(hProc);
        return false;
    }

    static const char asciiSig[] = "/Script/CoreUObject";
    static const wchar_t wideSig[] = L"/Script/CoreUObject";
    static const char ue4Sig[] = "++UE4+";
    static const char ue5Sig[] = "++UE5+";

    bool matched = false;
    std::vector<uint8_t> buf;
    for (const auto& s : secs) {
        char secName[9]{};
        std::memcpy(secName, s.Name, 8);
        if (std::strcmp(secName, ".rdata") != 0 && std::strcmp(secName, ".data") != 0) continue;

        size_t sz = s.Misc.VirtualSize ? s.Misc.VirtualSize : s.SizeOfRawData;
        size_t maxScan = (std::min)(sz, size_t(24ULL * 1024ULL * 1024ULL));
        const size_t chunk = 0x40000;
        buf.resize(chunk);

        for (size_t off = 0; off < maxScan; off += chunk) {
            size_t toRead = (std::min)(chunk, maxScan - off);
            SIZE_T got = 0;
            if (!ReadProcessMemory(hProc, reinterpret_cast<LPCVOID>(modBase + s.VirtualAddress + off), buf.data(), toRead, &got) || got < 32) {
                continue;
            }
            auto begin = buf.begin();
            auto end = buf.begin() + static_cast<ptrdiff_t>(got);

            if (std::search(begin, end, asciiSig, asciiSig + sizeof(asciiSig) - 1) != end ||
                std::search(begin, end, reinterpret_cast<const uint8_t*>(wideSig), reinterpret_cast<const uint8_t*>(wideSig) + sizeof(wideSig) - sizeof(wchar_t)) != end ||
                std::search(begin, end, ue4Sig, ue4Sig + sizeof(ue4Sig) - 1) != end ||
                std::search(begin, end, ue5Sig, ue5Sig + sizeof(ue5Sig) - 1) != end) {
                matched = true;
                break;
            }
        }
        if (matched) break;
    }

    CloseHandle(hProc);
    return matched;
}

inline std::vector<UnrealProcessCandidate> FindUnrealProcesses(std::vector<UnrealProcessCandidate>* outOtherWindowed = nullptr) {
    DWORD selfPid = GetCurrentProcessId();

    struct WinInfo {
        HWND hwnd = nullptr;
        std::string title;
        std::string cls;
        bool visible = false;
    };
    std::unordered_map<DWORD, WinInfo> pidWindows;

    struct EnumCtx {
        DWORD selfPid;
        std::unordered_map<DWORD, WinInfo>* map;
    } ctx{ selfPid, &pidWindows };

    EnumWindows([](HWND hwnd, LPARAM lParam) -> BOOL {
        auto* c = reinterpret_cast<EnumCtx*>(lParam);
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid == 0 || pid == c->selfPid) return TRUE;

        wchar_t clsBuf[256]{};
        wchar_t titleBuf[256]{};
        GetClassNameW(hwnd, clsBuf, 255);
        GetWindowTextW(hwnd, titleBuf, 255);
        std::string cls = WideToUtf8(clsBuf);
        std::string title = WideToUtf8(titleBuf);
        bool vis = IsWindowVisible(hwnd) != FALSE;

        if (!vis && !ContainsInsensitive(cls, "Unreal")) return TRUE;
        if (cls == "Shell_TrayWnd" || cls == "Progman" || cls == "WorkerW" || cls == "Windows.UI.Core.CoreWindow") return TRUE;

        auto& entry = (*c->map)[pid];
        bool better = (entry.hwnd == nullptr) ||
                      ContainsInsensitive(cls, "Unreal") ||
                      (!entry.visible && vis) ||
                      (entry.title.empty() && !title.empty());
        if (better) {
            entry.hwnd = hwnd;
            entry.cls = cls;
            entry.title = title;
            entry.visible = vis;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    std::vector<UnrealProcessCandidate> results;
    HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnap == INVALID_HANDLE_VALUE) return results;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(hSnap, &pe)) {
        do {
            DWORD pid = pe.th32ProcessID;
            if (pid == 0 || pid == selfPid) continue;
            std::string exeName = WideToUtf8(pe.szExeFile);
            if (exeName.empty() || IsExcludedHelperExe(exeName)) continue;

            auto wIt = pidWindows.find(pid);
            UnrealProcessCandidate cand;
            cand.Pid = pid;
            cand.ExeName = exeName;
            if (wIt != pidWindows.end()) {
                cand.Window = wIt->second.hwnd;
                cand.WindowClass = wIt->second.cls;
                cand.WindowTitle = wIt->second.title;
            }

            if (!cand.WindowClass.empty() && ContainsInsensitive(cand.WindowClass, "UnrealWindow")) {
                cand.Score = 100;
                results.push_back(std::move(cand));
                continue;
            }

            if (EndsWithInsensitive(exeName, "-Win64-Shipping.exe") ||
                EndsWithInsensitive(exeName, "-WinGDK-Shipping.exe") ||
                EndsWithInsensitive(exeName, "-Win32-Shipping.exe") ||
                EndsWithInsensitive(exeName, "-Win64-Test.exe") ||
                EndsWithInsensitive(exeName, "-Win64-Development.exe")) {
                cand.Score = 90;
                results.push_back(std::move(cand));
                continue;
            }

            if (wIt != pidWindows.end() && wIt->second.visible && !wIt->second.title.empty()) {
                if (ProbeProcessForUnrealSignature(pid, exeName)) {
                    cand.Score = 80;
                    results.push_back(std::move(cand));
                    continue;
                }
                if (outOtherWindowed) {
                    cand.Score = 10;
                    outOtherWindowed->push_back(std::move(cand));
                }
            }
        } while (Process32NextW(hSnap, &pe));
    }
    CloseHandle(hSnap);

    std::sort(results.begin(), results.end(), [](const UnrealProcessCandidate& a, const UnrealProcessCandidate& b) {
        if (a.Score != b.Score) return a.Score > b.Score;
        return a.ExeName < b.ExeName;
    });
    return results;
}

inline bool AttachToProcessById(DWORD pid, const std::string& knownExeName = "") {
    if (pid == 0) return false;

    HANDLE hProc = OpenProcess(PROCESS_VM_READ | PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (!hProc || hProc == INVALID_HANDLE_VALUE) {
        hProc = OpenProcess(PROCESS_ALL_ACCESS, FALSE, pid);
    }
    if (!hProc || hProc == INVALID_HANDLE_VALUE) {
        return false;
    }

    std::string exeName = knownExeName;
    if (exeName.empty()) {
        char imagePath[MAX_PATH]{};
        DWORD size = MAX_PATH;
        if (QueryFullProcessImageNameA(hProc, 0, imagePath, &size)) {
            std::string fullPath(imagePath);
            auto pos = fullPath.find_last_of("\\/");
            exeName = (pos != std::string::npos) ? fullPath.substr(pos + 1) : fullPath;
        }
    }

    if (exeName.empty()) {
        CloseHandle(hProc);
        return false;
    }

    Memory.ProcessId = pid;
    Memory.ProcessHandle = hProc;
    Memory.TargetProcess = exeName;
    if (Memory.GameName.empty()) {
        Memory.GameName = DeriveGameName(exeName);
    }
    Memory.ModuleBase = GetBaseAddress(exeName, pid, &Memory.ModuleSize);
    return Memory.ModuleBase != 0;
}

inline bool IsProcessRunning(DWORD ProcessId = Memory.ProcessId) {
    if (g_CustomReadMemory != nullptr) return true;
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, ProcessId);
    if (hProcess == NULL) {
        return false;
    }

    DWORD exitCode = 0;
    if (GetExitCodeProcess(hProcess, &exitCode)) {
        CloseHandle(hProcess);
        return exitCode == STILL_ACTIVE;
    }
    CloseHandle(hProcess);
    return false;
}

inline bool ReadBytes(uintptr_t address, void* outBuffer, size_t size, HANDLE ProcessHandle = Memory.ProcessHandle) {
    if (!outBuffer || size == 0 || !IsCanonicalUserAddress(address)) {
        return false;
    }
    if (g_CustomReadMemory != nullptr) {
        return g_CustomReadMemory(address, outBuffer, size);
    }
    if (!ProcessHandle || ProcessHandle == INVALID_HANDLE_VALUE) {
        return false;
    }
    SIZE_T bytesRead = 0;
    return ReadProcessMemory(ProcessHandle, reinterpret_cast<LPCVOID>(address), outBuffer, size, &bytesRead) != FALSE && bytesRead == size;
}

inline bool ReadBytesPartial(uintptr_t address, void* outBuffer, size_t size, size_t* outBytesRead = nullptr, HANDLE ProcessHandle = Memory.ProcessHandle) {
    if (!outBuffer || size == 0 || !IsCanonicalUserAddress(address)) {
        return false;
    }
    if (g_CustomReadMemory != nullptr) {
        if (g_CustomReadMemory(address, outBuffer, size)) {
            if (outBytesRead) *outBytesRead = size;
            return true;
        }
        return false;
    }
    if (!ProcessHandle || ProcessHandle == INVALID_HANDLE_VALUE) {
        return false;
    }
    SIZE_T bytesRead = 0;
    BOOL ok = ReadProcessMemory(ProcessHandle, reinterpret_cast<LPCVOID>(address), outBuffer, size, &bytesRead);
    if (outBytesRead) *outBytesRead = static_cast<size_t>(bytesRead);
    return ok != FALSE && bytesRead > 0;
}

template<typename T>
inline T Read(SIZE_T address, size_t size = sizeof(T), HANDLE ProcessHandle = Memory.ProcessHandle) {
    T buffer{};
    ReadBytes(static_cast<uintptr_t>(address), &buffer, size, ProcessHandle);
    return buffer;
}

template<typename T>
inline std::vector<T> ReadArray(uintptr_t address, size_t count) {
    if (count == 0) return {};
    std::vector<T> data(count);
    if (!ReadBytes(address, data.data(), count * sizeof(T))) {
        data.clear();
    }
    return data;
}

inline std::string ReadString(uintptr_t address, size_t maxSize = 100) {
    if (maxSize == 0 || !IsCanonicalUserAddress(address)) return "";
    std::vector<char> data(maxSize + 1, '\0');
    size_t readLen = 0;
    if (!ReadBytesPartial(address, data.data(), maxSize, &readLen)) {
        return "";
    }
    data[readLen] = '\0';
    return std::string(data.data());
}

inline std::string ReadStringNew(uintptr_t address, size_t size = 100) {
    if (size == 0 || !IsCanonicalUserAddress(address)) return "";
    std::string name(size, '\0');
    if (!ReadBytes(address, name.data(), size)) {
        return "";
    }
    return name;
}

inline std::string DecryptXorCypher(std::string Input, int size = 0) {
    if (size == 0) size = static_cast<int>(Input.size());
    std::string Output = Input;

    for (int i = 0; i < size; i++)
        Output[i] = Input[i] ^ size;

    return Output;
}
