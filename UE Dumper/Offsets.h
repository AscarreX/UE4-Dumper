#pragma once

#include "Includes.h"

namespace Offsets {
    inline uintptr_t PointerSize = sizeof(void*);

    inline bool isUE423 = true;
    inline bool useFField = true;
    inline bool isDereferencing = false;
    inline bool isXorDecrypt = false;
    inline bool isCasePreservingName = false;

    inline uintptr_t GWorld = 0x0;
    inline uintptr_t GNames = 0x0;
    inline uintptr_t GUObjectArray = 0x0;

    inline uintptr_t TNameEntryToNameString = 0x10;

    inline uintptr_t GNamesToFNamePool = 0x0;
    inline uintptr_t FNamePoolToCurrentBlock = 0x8;
    inline uintptr_t FNamePoolToCurrentByteCursor = 0xC;
    inline uintptr_t FNamePoolToBlocks = 0x10;
    inline uintptr_t FNameStride = 0x2;

    inline uintptr_t FNameEntryHeader = 0x0;
    inline uintptr_t FNameEntryToLenBit = 0x6;
    inline uintptr_t FNameEntryToString = 0x2;
    inline uintptr_t FNameSize = 0x8;

    inline uintptr_t FUObjectArrayToTUObjectArray = 0x10;
    inline uintptr_t FUObjectItemPadd = 0x0;
    inline uintptr_t FUObjectItemSize = 0x18;

    inline uintptr_t TUObjectArrayToMaxElements = 0x10;
    inline uintptr_t TUObjectArrayToNumElements = 0x14;
    inline uintptr_t TUObjectArrayToMaxChunks = 0x18;
    inline uintptr_t TUObjectArrayToNumChunks = 0x1C;
    inline uint32_t TUObjectArrayChunkSize = 0x10000;

    inline uintptr_t UObjectToInternalIndex = 0xC;
    inline uintptr_t UObjectToClassPrivate = 0x10;
    inline uintptr_t UObjectToFNameIndex = UObjectToClassPrivate + PointerSize;
    inline uintptr_t UObjectToOuterPrivate = UObjectToFNameIndex + PointerSize;

    inline uintptr_t FFieldToClass = 0x8;
    inline uintptr_t FFieldToNext = 0x20;
    inline uintptr_t FFieldToName = 0x28;
    inline uintptr_t FFieldClassToName = 0x0;

    inline uintptr_t UFieldToNext = 0x28;

    inline uintptr_t UStructToSuperStruct = 0x40;
    inline uintptr_t UStructToChildren = UStructToSuperStruct + PointerSize;
    inline uintptr_t UStructToChildProperties = 0x50;
    inline uintptr_t UStructToSize = 0x58;
    inline uintptr_t UStructToMinAlignment = 0x5C;

    inline uintptr_t UEnumToNames = 0x40;
    inline uintptr_t UEnumEntrySize = 0x10;

    inline uintptr_t UFunctionToFunctionFlags = 0xB0;
    inline uintptr_t UFunctionToFunc = UFunctionToFunctionFlags + UFieldToNext;

    inline uintptr_t UPropertyToElementSize = 0x3C;
    inline uintptr_t UPropertyToPropertyFlags = UPropertyToElementSize + 0x4;
    inline uintptr_t UPropertyToOffsetInternal = 0x4C;

    inline uintptr_t UBoolPropertyToFieldSize = 0x78;
    inline uintptr_t UBoolPropertyToByteOffset = UBoolPropertyToFieldSize + 0x1;
    inline uintptr_t UBoolPropertyToByteMask = UBoolPropertyToByteOffset + 0x1;
    inline uintptr_t UBoolPropertyToFieldMask = UBoolPropertyToByteMask + 0x1;

    inline uintptr_t UObjectPropertyToPropertyClass = UBoolPropertyToFieldSize;

    inline uintptr_t UMapPropertyToKeyProp = UBoolPropertyToFieldSize;
    inline uintptr_t UMapPropertyToValueProp = UMapPropertyToKeyProp + PointerSize;

    inline uintptr_t USetPropertyToElementProp = UBoolPropertyToFieldSize;

    inline uintptr_t UStructPropertyToStruct = UBoolPropertyToFieldSize;

    inline uintptr_t UArrayPropertyToInnerProperty = UBoolPropertyToFieldSize;

    inline uintptr_t UClassPropertyToMetaClass = UBoolPropertyToFieldSize + PointerSize;

    inline uintptr_t UInterfacePropertyToUInterface = UBoolPropertyToFieldSize;

    inline uintptr_t UEnumPropertyToUnderlyingProp = UBoolPropertyToFieldSize;
    inline uintptr_t UEnumPropertyToEnum = UBoolPropertyToFieldSize + PointerSize;
    inline uintptr_t UBytePropertyToEnum = UBoolPropertyToFieldSize;

    inline uintptr_t UWorldToPersistentLevel = 0x30;

    inline uintptr_t ULevelToAActors = 0x98;
    inline uintptr_t ULevelToAActorsCount = ULevelToAActors + PointerSize;

    inline int32_t ProcessEventIdx = -1;
    inline uintptr_t ProcessEventAddress = 0x0;

    inline void SyncBoolPropertyDerivedOffsets() {
        UBoolPropertyToByteOffset = UBoolPropertyToFieldSize + 0x1;
        UBoolPropertyToByteMask = UBoolPropertyToByteOffset + 0x1;
        UBoolPropertyToFieldMask = UBoolPropertyToByteMask + 0x1;
    }

    inline void ResetDefaults() {
        PointerSize = sizeof(void*);
        isUE423 = true;
        useFField = true;
        isDereferencing = false;
        isXorDecrypt = false;
        isCasePreservingName = false;

        GWorld = 0x0;
        GNames = 0x0;
        GUObjectArray = 0x0;

        TNameEntryToNameString = 0x10;

        GNamesToFNamePool = 0x0;
        FNamePoolToCurrentBlock = 0x8;
        FNamePoolToCurrentByteCursor = 0xC;
        FNamePoolToBlocks = 0x10;
        FNameStride = 0x2;

        FNameEntryHeader = 0x0;
        FNameEntryToLenBit = 0x6;
        FNameEntryToString = 0x2;
        FNameSize = 0x8;

        FUObjectArrayToTUObjectArray = 0x10;
        FUObjectItemPadd = 0x0;
        FUObjectItemSize = 0x18;

        TUObjectArrayToMaxElements = 0x10;
        TUObjectArrayToNumElements = 0x14;
        TUObjectArrayToMaxChunks = 0x18;
        TUObjectArrayToNumChunks = 0x1C;
        TUObjectArrayChunkSize = 0x10000;

        UObjectToInternalIndex = 0xC;
        UObjectToClassPrivate = 0x10;
        UObjectToFNameIndex = UObjectToClassPrivate + PointerSize;
        UObjectToOuterPrivate = UObjectToFNameIndex + PointerSize;

        FFieldToClass = 0x8;
        FFieldToNext = 0x20;
        FFieldToName = 0x28;
        FFieldClassToName = 0x0;

        UFieldToNext = 0x28;

        UStructToSuperStruct = 0x40;
        UStructToChildren = UStructToSuperStruct + PointerSize;
        UStructToChildProperties = 0x50;
        UStructToSize = 0x58;
        UStructToMinAlignment = 0x5C;

        UEnumToNames = 0x40;
        UEnumEntrySize = 0x10;

        UFunctionToFunctionFlags = 0xB0;
        UFunctionToFunc = UFunctionToFunctionFlags + UFieldToNext;

        UPropertyToElementSize = 0x3C;
        UPropertyToPropertyFlags = UPropertyToElementSize + 0x4;
        UPropertyToOffsetInternal = 0x4C;

        UBoolPropertyToFieldSize = 0x78;
        SyncBoolPropertyDerivedOffsets();

        UObjectPropertyToPropertyClass = UBoolPropertyToFieldSize;
        UMapPropertyToKeyProp = UBoolPropertyToFieldSize;
        UMapPropertyToValueProp = UMapPropertyToKeyProp + PointerSize;
        USetPropertyToElementProp = UBoolPropertyToFieldSize;
        UStructPropertyToStruct = UBoolPropertyToFieldSize;
        UArrayPropertyToInnerProperty = UBoolPropertyToFieldSize;
        UClassPropertyToMetaClass = UBoolPropertyToFieldSize + PointerSize;
        UInterfacePropertyToUInterface = UBoolPropertyToFieldSize;
        UEnumPropertyToUnderlyingProp = UBoolPropertyToFieldSize;
        UEnumPropertyToEnum = UBoolPropertyToFieldSize + PointerSize;
        UBytePropertyToEnum = UBoolPropertyToFieldSize;

        UWorldToPersistentLevel = 0x30;
        ULevelToAActors = 0x98;
        ULevelToAActorsCount = ULevelToAActors + PointerSize;

        ProcessEventIdx = -1;
        ProcessEventAddress = 0x0;
    }

    inline std::string FormatSummary() {
        std::ostringstream ss;
        ss << std::hex;
        ss << "=== Offsets ===\n";
        ss << "GNames        : 0x" << GNames << "\n";
        ss << "GUObjectArray : 0x" << GUObjectArray << "\n";
        ss << "GWorld        : 0x" << GWorld << "\n";
        ss << "ProcessEvent  : 0x" << ProcessEventAddress
           << " (Idx: " << std::dec << ProcessEventIdx << std::hex << ")\n";
        return ss.str();
    }

    inline void PrintSummary() {
        std::cout << "\n" << FormatSummary() << std::endl;
    }

    inline void SaveToFile(const std::string& path) {
        std::ofstream out(path, std::ios::out | std::ios::trunc);
        if (out.is_open()) {
            out << FormatSummary();
            out.close();
        }
    }
}
