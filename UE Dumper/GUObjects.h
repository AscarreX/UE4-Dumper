#pragma once

#include "FNames.h"

inline INT32 GetObjectCount() {
    if (Offsets::isUE423) {
        return Read<INT32>((Memory.ModuleBase + Offsets::GUObjectArray) + Offsets::FUObjectArrayToTUObjectArray + Offsets::TUObjectArrayToNumElements);
    }
    if (Offsets::isDereferencing) {
        return Read<INT32>(Read<uintptr_t>(Memory.ModuleBase + Offsets::GUObjectArray) + Offsets::FUObjectArrayToTUObjectArray + Offsets::TUObjectArrayToNumElements);
    }
    return Read<INT32>((Memory.ModuleBase + Offsets::GUObjectArray) + Offsets::FUObjectArrayToTUObjectArray + Offsets::TUObjectArrayToNumElements);
}

inline uintptr_t GetUObjectFromID(uint32_t index) {
    if (Offsets::isUE423) {
        uintptr_t TUObjectArray = Read<uintptr_t>(Memory.ModuleBase + Offsets::GUObjectArray + Offsets::FUObjectArrayToTUObjectArray);
        if (!IsCanonicalUserAddress(TUObjectArray)) return 0;

        uint32_t chunkIdx = index / Offsets::TUObjectArrayChunkSize;
        uint32_t elemIdx = index % Offsets::TUObjectArrayChunkSize;
        uintptr_t Chunk = Read<uintptr_t>(TUObjectArray + (static_cast<uintptr_t>(chunkIdx) * Offsets::PointerSize));
        if (!IsCanonicalUserAddress(Chunk)) return 0;

        return Read<uintptr_t>(Chunk + Offsets::FUObjectItemPadd + (static_cast<uintptr_t>(elemIdx) * Offsets::FUObjectItemSize));
    }

    uintptr_t FUObjectArray = Offsets::isDereferencing
        ? Read<uintptr_t>(Memory.ModuleBase + Offsets::GUObjectArray)
        : (Memory.ModuleBase + Offsets::GUObjectArray);
    if (!IsCanonicalUserAddress(FUObjectArray)) return 0;

    uintptr_t TUObjectArray = Read<uintptr_t>(FUObjectArray + Offsets::FUObjectArrayToTUObjectArray);
    if (!IsCanonicalUserAddress(TUObjectArray)) return 0;

    return Read<uintptr_t>(TUObjectArray + (static_cast<uintptr_t>(index) * Offsets::FUObjectItemSize));
}

inline std::vector<uintptr_t> ReadAllObjectsBulk() {
    std::vector<uintptr_t> objects;
    INT32 count = GetObjectCount();
    if (count <= 0 || count > 2000000) {
        return objects;
    }

    if (!Offsets::isUE423) {
        objects.reserve(static_cast<size_t>(count));
        for (INT32 i = 0; i < count; ++i) {
            objects.push_back(GetUObjectFromID(static_cast<uint32_t>(i)));
        }
        return objects;
    }

    uintptr_t TUObjectArray = Read<uintptr_t>(Memory.ModuleBase + Offsets::GUObjectArray + Offsets::FUObjectArrayToTUObjectArray);
    if (!IsCanonicalUserAddress(TUObjectArray)) return objects;

    uint32_t chunkSize = Offsets::TUObjectArrayChunkSize;
    uint32_t numChunks = (static_cast<uint32_t>(count) + chunkSize - 1) / chunkSize;
    std::vector<uintptr_t> chunkPtrs = ReadArray<uintptr_t>(TUObjectArray, numChunks);
    if (chunkPtrs.empty()) return objects;

    objects.resize(static_cast<size_t>(count), 0);
    std::vector<uint8_t> chunkBuf;

    for (uint32_t c = 0; c < numChunks; ++c) {
        if (!IsCanonicalUserAddress(chunkPtrs[c])) continue;
        uint32_t startIdx = c * chunkSize;
        uint32_t itemsInChunk = std::min<uint32_t>(chunkSize, static_cast<uint32_t>(count) - startIdx);
        size_t byteLen = static_cast<size_t>(itemsInChunk) * Offsets::FUObjectItemSize;
        chunkBuf.resize(byteLen);
        if (!ReadBytes(chunkPtrs[c], chunkBuf.data(), byteLen)) continue;

        for (uint32_t j = 0; j < itemsInChunk; ++j) {
            uintptr_t objPtr = 0;
            size_t off = static_cast<size_t>(j) * Offsets::FUObjectItemSize + Offsets::FUObjectItemPadd;
            if (off + sizeof(uintptr_t) <= chunkBuf.size()) {
                std::memcpy(&objPtr, chunkBuf.data() + off, sizeof(uintptr_t));
            }
            objects[startIdx + j] = objPtr;
        }
    }
    return objects;
}
