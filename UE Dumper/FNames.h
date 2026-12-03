#pragma once

#include "Memory.h"

struct FString {
    uintptr_t Data = 0;
    INT32 Count = 0;
    INT32 Max = 0;

    std::string toString() const {
        if (!Data || Count <= 0 || Count > 4096) return "";
        std::vector<uint16_t> chars = ReadArray<uint16_t>(Data, static_cast<size_t>(Count));
        if (chars.empty()) return "";
        std::string str;
        str.reserve(chars.size());
        for (uint16_t ch : chars) {
            if (ch == 0) break;
            str += (ch < 128) ? static_cast<char>(ch) : '?';
        }
        return str;
    }
};

struct WideStr {
    static bool is_surrogate(uint16_t uc) {
        return (uc - 0xd800u) < 2048u;
    }

    static bool is_high_surrogate(uint16_t uc) {
        return (uc & 0xfffffc00) == 0xd800;
    }

    static bool is_low_surrogate(uint16_t uc) {
        return (uc & 0xfffffc00) == 0xdc00;
    }

    static wchar_t surrogate_to_utf32(uint16_t high, uint16_t low) {
        return static_cast<wchar_t>((high << 10) + low - 0x35fdc00);
    }

    static std::wstring w_str(uintptr_t str, size_t len) {
        std::vector<uint16_t> source = ReadArray<uint16_t>(str, len);
        if (source.size() < len) return L"";
        std::wstring output;
        output.reserve(len);

        for (size_t i = 0; i < len; i++) {
            const uint16_t uc = source[i];
            if (!is_surrogate(uc)) {
                output.push_back(static_cast<wchar_t>(uc));
            } else if (is_high_surrogate(uc) && (i + 1) < len && is_low_surrogate(source[i + 1])) {
                output.push_back(surrogate_to_utf32(uc, source[i + 1]));
                ++i;
            } else {
                output.push_back(L'?');
            }
        }

        return output;
    }

    static std::string getString(uintptr_t StrPtr, int StrLength) {
        if (StrLength <= 0 || StrLength > 1024) return "";
        std::wstring str = w_str(StrPtr, static_cast<size_t>(StrLength));
        if (str.empty()) return "";

        int needed = WideCharToMultiByte(CP_UTF8, 0, str.c_str(), static_cast<int>(str.size()), nullptr, 0, nullptr, nullptr);
        if (needed <= 0) return "";
        std::string out(static_cast<size_t>(needed), '\0');
        WideCharToMultiByte(CP_UTF8, 0, str.c_str(), static_cast<int>(str.size()), out.data(), needed, nullptr, nullptr);
        return out;
    }
};

inline std::unordered_map<uint32_t, std::string> g_FNameCache;

inline void ClearFNameCache() {
    g_FNameCache.clear();
}

inline std::string GetNameFromFName(uint32_t index) {
    auto cached = g_FNameCache.find(index);
    if (cached != g_FNameCache.end()) {
        return cached->second;
    }

    std::string result = "None";

    if (Offsets::isUE423) {
        uint32_t Block = index >> 16;
        uint16_t Offset = static_cast<uint16_t>(index & 0xFFFF);

        uintptr_t FNamePool = (Memory.ModuleBase + Offsets::GNames) + Offsets::GNamesToFNamePool;
        uintptr_t NamePoolChunk = Read<uintptr_t>(FNamePool + Offsets::FNamePoolToBlocks + (static_cast<uintptr_t>(Block) * Offsets::PointerSize));
        if (!IsCanonicalUserAddress(NamePoolChunk)) {
            return result;
        }

        uintptr_t FNameEntry = NamePoolChunk + (Offsets::FNameStride * Offset);
        UINT16 FNameEntryHeader = Read<UINT16>(FNameEntry + Offsets::FNameEntryHeader);
        uintptr_t StrPtr = FNameEntry + Offsets::FNameEntryToString;
        int StrLength = static_cast<int>(FNameEntryHeader >> Offsets::FNameEntryToLenBit);
        bool wide = (FNameEntryHeader & 1) != 0;

        if (StrLength > 0 && StrLength < 250) {
            result = wide ? WideStr::getString(StrPtr, StrLength) : ReadStringNew(StrPtr, static_cast<size_t>(StrLength));
            if (Offsets::isXorDecrypt && !result.empty()) {
                result = DecryptXorCypher(result);
            }
            if (result.empty()) result = "None";
        }
    } else {
        uintptr_t TNameEntryArray = 0;
        if (Offsets::isDereferencing) {
            TNameEntryArray = Read<uintptr_t>(Read<uintptr_t>(Memory.ModuleBase + Offsets::GNames));
        } else {
            TNameEntryArray = Read<uintptr_t>(Memory.ModuleBase + Offsets::GNames);
        }
        if (!IsCanonicalUserAddress(TNameEntryArray)) {
            return result;
        }

        uintptr_t FNameEntryArray = Read<uintptr_t>(TNameEntryArray + ((index / 0x4000) * Offsets::PointerSize));
        if (!IsCanonicalUserAddress(FNameEntryArray)) {
            return result;
        }
        uintptr_t FNameEntry = Read<uintptr_t>(FNameEntryArray + ((index % 0x4000) * Offsets::PointerSize));
        if (!IsCanonicalUserAddress(FNameEntry)) {
            return result;
        }

        result = ReadString(FNameEntry + Offsets::TNameEntryToNameString);
        if (Offsets::isXorDecrypt && !result.empty()) {
            result = DecryptXorCypher(result);
        }
        if (result.empty()) result = "None";
    }

    if (g_FNameCache.size() < 250000) {
        g_FNameCache.emplace(index, result);
    }
    return result;
}
