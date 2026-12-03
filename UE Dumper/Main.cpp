#include "Dumper.h"

static std::string GetExeDir() {
    char path[MAX_PATH];
    if (GetModuleFileNameA(NULL, path, MAX_PATH) == 0) {
        return ".";
    }
    std::string exePath(path);
    return exePath.substr(0, exePath.find_last_of("\\/"));
}

static void PrintMenu() {
    std::cout << "\n=== UE4/UE5 Dumper Menu ===" << std::endl;
    std::cout << "1. Dump Strings (FNameStrings.txt)         - F1" << std::endl;
    std::cout << "2. Dump Objects (Objects.txt)              - F2" << std::endl;
    std::cout << "3. Dump SDK TXT (SDK.txt via GUObject)     - F3" << std::endl;
    std::cout << "4. Dump SDKW TXT (SDKW.txt via GWorld)     - F4" << std::endl;
    std::cout << "5. Dump Actors (ActorsDump.txt)            - F5" << std::endl;
    std::cout << "6. Dump Bones (BonesDump.txt)              - F6" << std::endl;
    std::cout << "7. Dump Internal C++ SDK                  - F7" << std::endl;
    std::cout << "8. Dump All (TXT + Internal C++ SDK)       - F8" << std::endl;
    std::cout << "9. Re-run Auto Offset Finder               - F9" << std::endl;
    std::cout << "10. Exit                                   - End" << std::endl;
}

static bool SelectAndAttachTarget() {
    while (true) {
        std::cout << "[*] Scanning for Unreal Engine window / process..." << std::endl;

        std::vector<UnrealProcessCandidate> otherWindowed;
        auto candidates = FindUnrealProcesses(&otherWindowed);

        if (candidates.size() == 1) {
            const auto& c = candidates[0];
            std::cout << "[+] Attached: " << c.ExeName << " (PID: " << c.Pid << ")" << std::endl;
            if (AttachToProcessById(c.Pid, c.ExeName)) {
                return true;
            }
            std::cerr << "[!] Failed to attach to " << c.ExeName << " (try running as Administrator)." << std::endl;
        } else if (candidates.size() > 1) {
            std::cout << "[+] Multiple Unreal processes detected:" << std::endl;
            for (size_t i = 0; i < candidates.size(); ++i) {
                const auto& c = candidates[i];
                std::cout << "  [" << (i + 1) << "] " << c.ExeName
                          << " (PID: " << c.Pid << ")";
                if (!c.WindowTitle.empty()) std::cout << " - \"" << c.WindowTitle << "\"";
                std::cout << std::endl;
            }
            std::cout << "Select index (or 0 to rescan): ";
            std::string input;
            std::getline(std::cin, input);
            if (!input.empty()) {
                int idx = std::atoi(input.c_str());
                if (idx >= 1 && idx <= static_cast<int>(candidates.size())) {
                    const auto& c = candidates[idx - 1];
                    if (AttachToProcessById(c.Pid, c.ExeName)) {
                        return true;
                    }
                    std::cerr << "[!] Failed to attach to " << c.ExeName << " (try running as Administrator)." << std::endl;
                }
            }
            continue;
        } else {
            std::cout << "[!] No Unreal Engine process detected automatically." << std::endl;
            if (!otherWindowed.empty()) {
                std::cout << "\nVisible windowed processes:" << std::endl;
                size_t limit = (std::min)(otherWindowed.size(), size_t(20));
                for (size_t i = 0; i < limit; ++i) {
                    const auto& c = otherWindowed[i];
                    std::cout << "  [" << (i + 1) << "] " << c.ExeName
                              << " (PID: " << c.Pid << ", Class: " << c.WindowClass << ")"
                              << " - \"" << c.WindowTitle << "\"" << std::endl;
                }
            }
            std::cout << "\nEnter index, process name (e.g. Stray-Win64-Shipping.exe), PID, or press Enter to rescan (q to quit): ";
            std::string input;
            std::getline(std::cin, input);

            if (input == "q" || input == "Q") return false;
            if (input.empty()) continue;

            bool allDigits = std::all_of(input.begin(), input.end(), [](unsigned char ch) { return std::isdigit(ch) != 0; });
            if (allDigits) {
                int val = std::atoi(input.c_str());
                if (val >= 1 && val <= static_cast<int>((std::min)(otherWindowed.size(), size_t(20)))) {
                    const auto& c = otherWindowed[val - 1];
                    if (AttachToProcessById(c.Pid, c.ExeName)) return true;
                } else if (val > 0) {
                    if (AttachToProcessById(static_cast<DWORD>(val))) return true;
                }
            } else {
                std::string exe = input;
                if (!EndsWithInsensitive(exe, ".exe")) exe += ".exe";
                int pid = GetProcessID(exe);
                if (pid > 0 && AttachToProcessById(static_cast<DWORD>(pid), exe)) {
                    return true;
                }
                std::cerr << "[!] Could not find or attach to \"" << exe << "\"." << std::endl;
            }
        }
    }
}

void RunKeyLoop(const std::string& baseDir) {
    std::vector<KeyAction> actions = {
        { VK_F1,  "Dump String", [&] { DumpStrings(baseDir); } },
        { VK_F2,  "Objects Dump", [&] { DumpObjects(baseDir); } },
        { VK_F3,  "SDK Dump (GUObject)", [&] { DumpSDK(baseDir); } },
        { VK_F4,  "SDKW Dump (GWorld)", [&] { DumpSDKW(baseDir); } },
        { VK_F5,  "Dump Actors", [&] { DumpActors(baseDir); } },
        { VK_F6,  "Dump Bones", [&] { BonesDump(baseDir); } },
        { VK_F7,  "Internal C++ SDK", [&] { DumpInternalSDK(baseDir); } },
        { VK_F8,  "Dump All", [&] { DumpAll(baseDir); } },
        { VK_F9,  "Re-run Offset Finder", [&] {
            if (OffsetFinder::FindAll()) {
                Offsets::PrintSummary();
                Offsets::SaveToFile(baseDir + "\\OffsetsDump.txt");
            }
            PrintMenu();
        }},
        { VK_END, "Exit", [&] {
            std::cout << "Exiting program...\n";
            if (Memory.ProcessHandle) CloseHandle(Memory.ProcessHandle);
            PostQuitMessage(0);
            exit(0);
        }}
    };

    while (IsProcessRunning()) {
        for (const auto& action : actions) {
            if (GetAsyncKeyState(action.key) & 1) {
                action.action();
            }
        }
        Sleep(50);
    }
}

int main() {
    if (!SelectAndAttachTarget()) {
        return 1;
    }

    std::cout << "[*] Target Process : " << Memory.TargetProcess << " (" << Memory.GameName << ")" << std::endl;
    std::cout << "[*] Process ID     : " << Memory.ProcessId << std::endl;
    std::cout << "[*] Module Base    : 0x" << std::hex << Memory.ModuleBase
              << " (Size: 0x" << Memory.ModuleSize << ")" << std::dec << std::endl;

    if (!OffsetFinder::FindAll()) {
        std::cout << "[!] Could not resolve all offsets automatically." << std::endl;
        std::cout << "[!] Press F9 once the game finishes loading." << std::endl;
    } else {
        Offsets::PrintSummary();
    }

    std::string baseDir = GetExeDir() + "\\Dumped\\" + Memory.GameName;
    if (!fs::exists(baseDir)) {
        if (!fs::create_directories(baseDir)) {
            std::cerr << "[!] Failed to create directory: " << baseDir << std::endl;
        }
    }

    Offsets::SaveToFile(baseDir + "\\OffsetsDump.txt");
    std::cout << "[*] Output directory: " << baseDir << std::endl;

    PrintMenu();
    RunKeyLoop(baseDir);

    return 0;
}
