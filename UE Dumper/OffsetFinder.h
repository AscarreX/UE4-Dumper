#pragma once

#include "Structures.h"

namespace OffsetFinder {

    struct SectionInfo {
        std::string Name;
        uintptr_t VirtualAddress = 0;
        size_t VirtualSize = 0;
        DWORD Characteristics = 0;
        std::vector<uint8_t> Data;
    };

    struct ModuleImage {
        uintptr_t Base = 0;
        size_t Size = 0;
        std::vector<SectionInfo> Sections;

        bool Load() {
            Base = Memory.ModuleBase;
            Size = Memory.ModuleSize;
            Sections.clear();
            if (!IsCanonicalUserAddress(Base)) return false;

            IMAGE_DOS_HEADER dos{};
            if (!ReadBytes(Base, &dos, sizeof(dos)) || dos.e_magic != IMAGE_DOS_SIGNATURE) {
                return false;
            }

            IMAGE_NT_HEADERS nt{};
            if (!ReadBytes(Base + dos.e_lfanew, &nt, sizeof(nt)) || nt.Signature != IMAGE_NT_SIGNATURE) {
                return false;
            }

            if (Size == 0) {
                Size = nt.OptionalHeader.SizeOfImage;
                Memory.ModuleSize = Size;
            }

            const WORD numSections = nt.FileHeader.NumberOfSections;
            if (numSections == 0 || numSections > 64) return false;

            const uintptr_t secHeaderAddr = Base + dos.e_lfanew + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) + nt.FileHeader.SizeOfOptionalHeader;
            std::vector<IMAGE_SECTION_HEADER> headers(numSections);
            if (!ReadBytes(secHeaderAddr, headers.data(), numSections * sizeof(IMAGE_SECTION_HEADER))) {
                return false;
            }

            for (const auto& hdr : headers) {
                SectionInfo sec;
                char nameBuf[9]{};
                std::memcpy(nameBuf, hdr.Name, 8);
                sec.Name = nameBuf;
                sec.VirtualAddress = hdr.VirtualAddress;
                sec.VirtualSize = hdr.Misc.VirtualSize ? hdr.Misc.VirtualSize : hdr.SizeOfRawData;
                sec.Characteristics = hdr.Characteristics;
                Sections.push_back(std::move(sec));
            }
            return true;
        }

        bool ReadSectionData(SectionInfo& sec) {
            if (!sec.Data.empty()) return true;
            if (sec.VirtualSize == 0 || sec.VirtualSize > 512ULL * 1024ULL * 1024ULL) return false;

            sec.Data.resize(sec.VirtualSize, 0);
            const size_t chunkSize = 0x10000;
            for (size_t off = 0; off < sec.VirtualSize; off += chunkSize) {
                size_t toRead = std::min(chunkSize, sec.VirtualSize - off);
                if (!ReadBytes(Base + sec.VirtualAddress + off, sec.Data.data() + off, toRead)) {
                    for (size_t p = 0; p < toRead; p += 0x1000) {
                        size_t pRead = std::min<size_t>(0x1000, toRead - p);
                        ReadBytes(Base + sec.VirtualAddress + off + p, sec.Data.data() + off + p, pRead);
                    }
                }
            }
            return true;
        }

        bool IsInCodeSection(uintptr_t addr) const {
            if (addr < Base) return false;
            uintptr_t rva = addr - Base;
            for (const auto& s : Sections) {
                if ((s.Characteristics & IMAGE_SCN_MEM_EXECUTE) || s.Name == ".text") {
                    if (rva >= s.VirtualAddress && rva < s.VirtualAddress + s.VirtualSize) {
                        return true;
                    }
                }
            }
            return false;
        }
    };

    inline bool IsLikelyNameChar(char c) {
        return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '/' || c == '.';
    }

    inline bool TryMatchFNameBlock0(const uint8_t* b0, size_t len, uintptr_t& outStride, uintptr_t& outHeaderOff, uintptr_t& outStrOff, uintptr_t& outLenBit, bool& outCasePreserving) {
        if (len < 32) return false;

        struct LayoutCandidate {
            uintptr_t stride;
            uintptr_t headerOff;
            uintptr_t strOff;
            uintptr_t lenBit;
            bool casePreserving;
        };

        static const LayoutCandidate layouts[] = {
            { 2, 0, 2, 6, false },
            { 4, 4, 6, 6, true  },
            { 4, 0, 2, 6, false },
            { 4, 0, 4, 6, false },
            { 2, 0, 2, 1, false },
        };

        for (const auto& cfg : layouts) {
            if (cfg.strOff + 4 >= len) continue;

            uint16_t hdr0 = 0;
            std::memcpy(&hdr0, b0 + cfg.headerOff, sizeof(uint16_t));
            bool wide0 = (hdr0 & 1) != 0;
            uint32_t len0 = hdr0 >> cfg.lenBit;
            if (wide0 || len0 != 4) continue;
            if (std::memcmp(b0 + cfg.strOff, "None", 4) != 0) continue;

            uintptr_t entry0Bytes = cfg.strOff + 4;
            uintptr_t nextEntry = (entry0Bytes + cfg.stride - 1) & ~(cfg.stride - 1);
            if (nextEntry + cfg.strOff + 12 >= len) continue;

            uint16_t hdr1 = 0;
            std::memcpy(&hdr1, b0 + nextEntry + cfg.headerOff, sizeof(uint16_t));
            bool wide1 = (hdr1 & 1) != 0;
            uint32_t len1 = hdr1 >> cfg.lenBit;
            if (wide1) continue;

            if (len1 == 12 && std::memcmp(b0 + nextEntry + cfg.strOff, "ByteProperty", 12) == 0) {
                outStride = cfg.stride;
                outHeaderOff = cfg.headerOff;
                outStrOff = cfg.strOff;
                outLenBit = cfg.lenBit;
                outCasePreserving = cfg.casePreserving;
                return true;
            }
            if (len1 == 11 && std::memcmp(b0 + nextEntry + cfg.strOff, "IntProperty", 11) == 0) {
                outStride = cfg.stride;
                outHeaderOff = cfg.headerOff;
                outStrOff = cfg.strOff;
                outLenBit = cfg.lenBit;
                outCasePreserving = cfg.casePreserving;
                return true;
            }
        }
        return false;
    }

    inline bool FindFNamePool(ModuleImage& img) {
        for (auto& sec : img.Sections) {
            if (!(sec.Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            if (sec.Name == ".rsrc" || sec.Name == ".reloc" || sec.Name == ".pdata") continue;
            if (!img.ReadSectionData(sec) || sec.Data.size() < 0x30) continue;

            const size_t limit = sec.Data.size() - 0x28;
            for (size_t off = 0; off <= limit; off += 8) {
                uint32_t currentBlock = 0;
                uint32_t currentCursor = 0;
                uintptr_t block0 = 0;
                uintptr_t block1 = 0;

                std::memcpy(&currentBlock, sec.Data.data() + off + 0x8, sizeof(uint32_t));
                std::memcpy(&currentCursor, sec.Data.data() + off + 0xC, sizeof(uint32_t));
                std::memcpy(&block0, sec.Data.data() + off + 0x10, sizeof(uintptr_t));
                std::memcpy(&block1, sec.Data.data() + off + 0x18, sizeof(uintptr_t));

                if (currentBlock > 0x400) continue;
                if (currentCursor < 0x10 || currentCursor > 0x40000) continue;
                if (!IsCanonicalUserAddress(block0)) continue;
                if (currentBlock >= 1 && !IsCanonicalUserAddress(block1)) continue;

                uint8_t b0[64]{};
                if (!ReadBytes(block0, b0, sizeof(b0))) continue;

                uintptr_t stride = 2, hdrOff = 0, strOff = 2, lenBit = 6;
                bool casePreserving = false;
                if (TryMatchFNameBlock0(b0, sizeof(b0), stride, hdrOff, strOff, lenBit, casePreserving)) {
                    Offsets::isUE423 = true;
                    Offsets::GNames = sec.VirtualAddress + off;
                    Offsets::GNamesToFNamePool = 0x0;
                    Offsets::FNamePoolToCurrentBlock = 0x8;
                    Offsets::FNamePoolToCurrentByteCursor = 0xC;
                    Offsets::FNamePoolToBlocks = 0x10;
                    Offsets::FNameStride = stride;
                    Offsets::FNameEntryHeader = hdrOff;
                    Offsets::FNameEntryToString = strOff;
                    Offsets::FNameEntryToLenBit = lenBit;
                    Offsets::isCasePreservingName = casePreserving;
                    Offsets::FNameSize = casePreserving ? 0x10 : 0x8;
                    ClearFNameCache();
                    return true;
                }
            }
        }

        for (auto& sec : img.Sections) {
            if (!(sec.Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            if (!img.ReadSectionData(sec) || sec.Data.size() < 0x10) continue;

            for (size_t off = 0; off + 8 <= sec.Data.size(); off += 8) {
                uintptr_t tnameArray = 0;
                std::memcpy(&tnameArray, sec.Data.data() + off, sizeof(uintptr_t));
                if (!IsCanonicalUserAddress(tnameArray)) continue;

                uintptr_t chunk0 = Read<uintptr_t>(tnameArray);
                if (!IsCanonicalUserAddress(chunk0)) continue;

                uintptr_t entry0 = Read<uintptr_t>(chunk0);
                uintptr_t entry1 = Read<uintptr_t>(chunk0 + sizeof(uintptr_t));
                if (!IsCanonicalUserAddress(entry0) || !IsCanonicalUserAddress(entry1)) continue;

                for (uintptr_t strOff : { uintptr_t(0x10), uintptr_t(0x8), uintptr_t(0xC), uintptr_t(0x18) }) {
                    std::string s0 = ReadString(entry0 + strOff, 16);
                    std::string s1 = ReadString(entry1 + strOff, 24);
                    if (s0 == "None" && (s1 == "ByteProperty" || s1 == "IntProperty")) {
                        Offsets::isUE423 = false;
                        Offsets::isDereferencing = false;
                        Offsets::GNames = sec.VirtualAddress + off;
                        Offsets::TNameEntryToNameString = strOff;
                        ClearFNameCache();
                        return true;
                    }
                }
            }
        }

        std::cout << "[!] Failed to locate GNames" << std::endl;
        return false;
    }

    inline bool ProbeUObjectLayout(uintptr_t obj0, uintptr_t obj1, uintptr_t obj2) {
        if (!IsCanonicalUserAddress(obj0) || !IsCanonicalUserAddress(obj1) || !IsCanonicalUserAddress(obj2)) {
            return false;
        }

        uint8_t b0[0x40]{}, b1[0x40]{}, b2[0x40]{};
        if (!ReadBytes(obj0, b0, sizeof(b0)) || !ReadBytes(obj1, b1, sizeof(b1)) || !ReadBytes(obj2, b2, sizeof(b2))) {
            return false;
        }

        uintptr_t idxOff = 0;
        bool foundIdx = false;
        for (uintptr_t o = 0x8; o <= 0x20; o += 4) {
            int32_t i0 = 0, i1 = 0, i2 = 0;
            std::memcpy(&i0, b0 + o, 4);
            std::memcpy(&i1, b1 + o, 4);
            std::memcpy(&i2, b2 + o, 4);
            if (i0 == 0 && i1 == 1 && i2 == 2) {
                idxOff = o;
                foundIdx = true;
                break;
            }
        }
        if (!foundIdx) return false;

        uintptr_t clsOff = 0, nameOff = 0;
        bool foundClsAndName = false;
        for (uintptr_t cOff : { uintptr_t(0x10), uintptr_t(0x8), uintptr_t(0x18), uintptr_t(0x20) }) {
            uintptr_t c0 = 0;
            std::memcpy(&c0, b0 + cOff, sizeof(uintptr_t));
            if (!IsCanonicalUserAddress(c0)) continue;

            for (uintptr_t nOff = 0x10; nOff <= 0x28; nOff += 4) {
                if (nOff == cOff || nOff == idxOff) continue;
                uint32_t nameIdx0 = 0, nameIdx1 = 0, nameIdx2 = 0;
                std::memcpy(&nameIdx0, b0 + nOff, 4);
                std::memcpy(&nameIdx1, b1 + nOff, 4);
                std::memcpy(&nameIdx2, b2 + nOff, 4);

                std::string n0 = GetNameFromFName(nameIdx0);
                std::string n1 = GetNameFromFName(nameIdx1);
                std::string n2 = GetNameFromFName(nameIdx2);
                if (n0 == "None" || n1 == "None" || n2 == "None") continue;

                uint32_t cNameIdx = Read<uint32_t>(c0 + nOff);
                std::string cn0 = GetNameFromFName(cNameIdx);
                if (cn0 == "Package" || cn0 == "Class" || n0.find("CoreUObject") != std::string::npos) {
                    clsOff = cOff;
                    nameOff = nOff;
                    foundClsAndName = true;
                    break;
                }
            }
            if (foundClsAndName) break;
        }
        if (!foundClsAndName) return false;

        uintptr_t outerOff = nameOff + 8;
        for (uintptr_t oOff : { nameOff + 8, nameOff + 12, nameOff + 16, nameOff + 4 }) {
            if (oOff + 8 > sizeof(b0)) continue;
            uintptr_t out0 = 0, out1 = 0, out2 = 0;
            std::memcpy(&out0, b0 + oOff, sizeof(uintptr_t));
            std::memcpy(&out1, b1 + oOff, sizeof(uintptr_t));
            std::memcpy(&out2, b2 + oOff, sizeof(uintptr_t));

            uint32_t nameIdx0 = 0;
            std::memcpy(&nameIdx0, b0 + nameOff, 4);
            std::string n0 = GetNameFromFName(nameIdx0);
            if (n0.find("CoreUObject") != std::string::npos && out0 == 0) {
                if (out1 == obj0 || out2 == obj0 || IsCanonicalUserAddress(out1)) {
                    outerOff = oOff;
                    break;
                }
            } else if ((out0 == 0 || IsCanonicalUserAddress(out0)) && (out1 == 0 || IsCanonicalUserAddress(out1))) {
                outerOff = oOff;
                break;
            }
        }

        Offsets::UObjectToInternalIndex = idxOff;
        Offsets::UObjectToClassPrivate = clsOff;
        Offsets::UObjectToFNameIndex = nameOff;
        Offsets::UObjectToOuterPrivate = outerOff;
        if (outerOff > nameOff && (outerOff - nameOff) >= 8 && (outerOff - nameOff) <= 16) {
            Offsets::FNameSize = outerOff - nameOff;
            if (Offsets::FNameSize >= 12) {
                Offsets::isCasePreservingName = true;
            }
        }
        return true;
    }

    inline bool FindGUObjectArray(ModuleImage& img) {
        for (auto& sec : img.Sections) {
            if (!(sec.Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            if (sec.Name == ".rsrc" || sec.Name == ".reloc" || sec.Name == ".pdata") continue;
            if (!img.ReadSectionData(sec) || sec.Data.size() < 0x30) continue;

            const size_t limit = sec.Data.size() - 0x20;
            for (size_t off = 0; off <= limit; off += 8) {
                uintptr_t objectsPtr = 0;
                uintptr_t preAllocPtr = 0;
                int32_t maxElements = 0;
                int32_t numElements = 0;
                int32_t maxChunks = 0;
                int32_t numChunks = 0;

                std::memcpy(&objectsPtr, sec.Data.data() + off + 0x0, sizeof(uintptr_t));
                std::memcpy(&preAllocPtr, sec.Data.data() + off + 0x8, sizeof(uintptr_t));
                std::memcpy(&maxElements, sec.Data.data() + off + 0x10, sizeof(int32_t));
                std::memcpy(&numElements, sec.Data.data() + off + 0x14, sizeof(int32_t));
                std::memcpy(&maxChunks, sec.Data.data() + off + 0x18, sizeof(int32_t));
                std::memcpy(&numChunks, sec.Data.data() + off + 0x1C, sizeof(int32_t));

                if (!IsCanonicalUserAddress(objectsPtr)) continue;
                if (preAllocPtr != 0 && !IsCanonicalUserAddress(preAllocPtr)) continue;
                if (maxElements < 0x1000 || maxElements > 0x4000000) continue;
                if (numElements < 100 || numElements > maxElements) continue;
                if (maxChunks < 1 || maxChunks > 0x2000) continue;
                if (numChunks < 1 || numChunks > maxChunks) continue;

                int32_t expectedChunks = (numElements + 0xFFFF) / 0x10000;
                if (numChunks != expectedChunks) continue;

                uintptr_t chunk0 = Read<uintptr_t>(objectsPtr);
                if (!IsCanonicalUserAddress(chunk0)) continue;

                uint8_t chunkBuf[0x80]{};
                if (!ReadBytes(chunk0, chunkBuf, sizeof(chunkBuf))) continue;

                bool matched = false;
                for (uintptr_t itemSize : { uintptr_t(0x18), uintptr_t(0x10), uintptr_t(0x20) }) {
                    for (uintptr_t pad : { uintptr_t(0x0), uintptr_t(0x8) }) {
                        if (pad + 2 * itemSize + sizeof(uintptr_t) > sizeof(chunkBuf)) continue;
                        uintptr_t o0 = 0, o1 = 0, o2 = 0;
                        std::memcpy(&o0, chunkBuf + pad + 0 * itemSize, sizeof(uintptr_t));
                        std::memcpy(&o1, chunkBuf + pad + 1 * itemSize, sizeof(uintptr_t));
                        std::memcpy(&o2, chunkBuf + pad + 2 * itemSize, sizeof(uintptr_t));

                        if (ProbeUObjectLayout(o0, o1, o2)) {
                            Offsets::FUObjectItemSize = itemSize;
                            Offsets::FUObjectItemPadd = pad;
                            Offsets::TUObjectArrayToMaxElements = 0x10;
                            Offsets::TUObjectArrayToNumElements = 0x14;
                            Offsets::TUObjectArrayToMaxChunks = 0x18;
                            Offsets::TUObjectArrayToNumChunks = 0x1C;
                            Offsets::TUObjectArrayChunkSize = 0x10000;

                            if (off >= 0x10) {
                                Offsets::GUObjectArray = sec.VirtualAddress + off - 0x10;
                                Offsets::FUObjectArrayToTUObjectArray = 0x10;
                            } else {
                                Offsets::GUObjectArray = sec.VirtualAddress + off;
                                Offsets::FUObjectArrayToTUObjectArray = 0x0;
                            }
                            matched = true;
                            break;
                        }
                    }
                    if (matched) break;
                }

                if (matched) {
                    return true;
                }
            }
        }

        std::cout << "[!] Failed to locate GUObjectArray" << std::endl;
        return false;
    }

    struct CoreObjectsCache {
        std::vector<uintptr_t> AllObjects;
        std::unordered_set<uintptr_t> ObjectSet;
        std::unordered_map<std::string, uintptr_t> ClassesByName;
        std::unordered_map<std::string, uintptr_t> StructsByName;
        std::unordered_map<std::string, uintptr_t> EnumsByName;
        std::vector<uintptr_t> AllStructsAndClasses;
        std::vector<uintptr_t> AllEnums;

        void Build() {
            AllObjects = ReadAllObjectsBulk();
            ObjectSet.reserve(AllObjects.size());
            for (uintptr_t obj : AllObjects) {
                if (!UObject::isValid(obj)) continue;
                ObjectSet.insert(obj);
                std::string clsName = UObject::getClassName(obj);
                std::string objName = UObject::getName(obj);

                if (clsName == "Class") {
                    ClassesByName.try_emplace(objName, obj);
                    AllStructsAndClasses.push_back(obj);
                } else if (clsName == "ScriptStruct") {
                    StructsByName.try_emplace(objName, obj);
                    AllStructsAndClasses.push_back(obj);
                } else if (clsName == "Enum") {
                    EnumsByName.try_emplace(objName, obj);
                    AllEnums.push_back(obj);
                }
            }
        }

        uintptr_t FindClass(const std::string& name) const {
            auto it = ClassesByName.find(name);
            return (it != ClassesByName.end()) ? it->second : 0;
        }

        uintptr_t FindStruct(const std::string& name) const {
            auto it = StructsByName.find(name);
            return (it != StructsByName.end()) ? it->second : 0;
        }

        uintptr_t FindEnum(const std::string& name) const {
            auto it = EnumsByName.find(name);
            return (it != EnumsByName.end()) ? it->second : 0;
        }
    };

    inline bool FindUStructAndFieldOffsets(const CoreObjectsCache& core) {
        uintptr_t clsObject = core.FindClass("Object");
        uintptr_t clsField = core.FindClass("Field");
        uintptr_t clsStruct = core.FindClass("Struct");
        uintptr_t clsClass = core.FindClass("Class");
        uintptr_t clsActor = core.FindClass("Actor");

        if (clsClass && clsStruct) {
            for (uintptr_t off = 0x20; off <= 0x80; off += 8) {
                uintptr_t sup = Read<uintptr_t>(clsClass + off);
                if (sup == clsStruct) {
                    uintptr_t sup2 = Read<uintptr_t>(clsStruct + off);
                    if (sup2 == clsField || sup2 == clsObject) {
                        Offsets::UStructToSuperStruct = off;
                        break;
                    }
                }
            }
        }

        uintptr_t sColor = core.FindStruct("Color");
        uintptr_t sLinearColor = core.FindStruct("LinearColor");
        uintptr_t sGuid = core.FindStruct("Guid");
        uintptr_t sVector = core.FindStruct("Vector");

        if (sColor && sGuid) {
            for (uintptr_t off = Offsets::UStructToSuperStruct + 8; off <= Offsets::UStructToSuperStruct + 0x50; off += 4) {
                int32_t szColor = Read<int32_t>(sColor + off);
                int32_t szGuid = Read<int32_t>(sGuid + off);
                int32_t szLinear = sLinearColor ? Read<int32_t>(sLinearColor + off) : 16;
                int32_t szVector = sVector ? Read<int32_t>(sVector + off) : 12;

                if (szColor == 4 && szGuid == 16 && szLinear == 16 && (szVector == 12 || szVector == 24)) {
                    Offsets::UStructToSize = off;
                    Offsets::UStructToMinAlignment = off + 4;
                    break;
                }
            }
        }

        auto isFunctionObj = [&](uintptr_t ptr) -> bool {
            if (!core.ObjectSet.count(ptr)) return false;
            return UObject::getClassName(ptr) == "Function";
        };

        uintptr_t funcProbeClass = clsActor ? clsActor : core.FindClass("KismetSystemLibrary");
        if (!funcProbeClass) funcProbeClass = clsObject;

        if (funcProbeClass) {
            for (uintptr_t childOff = Offsets::UStructToSuperStruct + 8; childOff <= Offsets::UStructToSize; childOff += 8) {
                uintptr_t firstChild = Read<uintptr_t>(funcProbeClass + childOff);
                if (!isFunctionObj(firstChild)) continue;

                Offsets::UStructToChildren = childOff;
                for (uintptr_t nextOff = 0x18; nextOff <= 0x48; nextOff += 8) {
                    uintptr_t second = Read<uintptr_t>(firstChild + nextOff);
                    if (isFunctionObj(second)) {
                        Offsets::UFieldToNext = nextOff;
                        break;
                    }
                }
                break;
            }
        }

        uintptr_t probeStruct = sColor ? sColor : sVector;
        if (probeStruct) {
            uintptr_t legacyChild = Read<uintptr_t>(probeStruct + Offsets::UStructToChildren);
            if (core.ObjectSet.count(legacyChild)) {
                Offsets::useFField = false;
                Offsets::UStructToChildProperties = Offsets::UStructToChildren;
            } else {
                Offsets::useFField = true;
                bool foundFField = false;
                for (uintptr_t cpOff = Offsets::UStructToSuperStruct + 8; cpOff < Offsets::UStructToSize; cpOff += 8) {
                    uintptr_t firstProp = Read<uintptr_t>(probeStruct + cpOff);
                    if (!IsCanonicalUserAddress(firstProp) || core.ObjectSet.count(firstProp)) continue;

                    for (uintptr_t clsOff : { uintptr_t(0x8), uintptr_t(0x10) }) {
                        uintptr_t fClass = Read<uintptr_t>(firstProp + clsOff);
                        if (!IsCanonicalUserAddress(fClass)) continue;

                        for (uintptr_t fClsNameOff : { uintptr_t(0x0), uintptr_t(0x8) }) {
                            std::string propType = GetNameFromFName(Read<uint32_t>(fClass + fClsNameOff));
                            bool expectedType = sColor ? (propType == "ByteProperty") : (propType == "FloatProperty" || propType == "DoubleProperty");
                            if (!expectedType) continue;

                            for (uintptr_t nameOff : { uintptr_t(0x28), uintptr_t(0x20), uintptr_t(0x24), uintptr_t(0x30), uintptr_t(0x18) }) {
                                std::string propName = GetNameFromFName(Read<uint32_t>(firstProp + nameOff));
                                bool expectedName = sColor
                                    ? (propName == "B" || propName == "R" || propName == "G" || propName == "A")
                                    : (propName == "X");
                                if (!expectedName) continue;

                                for (uintptr_t nextOff : { uintptr_t(0x20), uintptr_t(0x18), uintptr_t(0x28), uintptr_t(0x10) }) {
                                    uintptr_t secondProp = Read<uintptr_t>(firstProp + nextOff);
                                    if (!IsCanonicalUserAddress(secondProp)) continue;
                                    std::string propName2 = GetNameFromFName(Read<uint32_t>(secondProp + nameOff));
                                    bool expectedName2 = sColor
                                        ? (propName2 == "B" || propName2 == "R" || propName2 == "G" || propName2 == "A") && (propName2 != propName)
                                        : (propName2 == "Y");
                                    if (!expectedName2) continue;

                                    Offsets::UStructToChildProperties = cpOff;
                                    Offsets::FFieldToClass = clsOff;
                                    Offsets::FFieldClassToName = fClsNameOff;
                                    Offsets::FFieldToName = nameOff;
                                    Offsets::FFieldToNext = nextOff;
                                    foundFField = true;
                                    break;
                                }
                                if (foundFField) break;
                            }
                            if (foundFField) break;
                        }
                        if (foundFField) break;
                    }
                    if (foundFField) break;
                }
            }
        }

        return true;
    }

    inline uintptr_t GetFirstProperty(uintptr_t structObj) {
        return Offsets::useFField
            ? Read<uintptr_t>(structObj + Offsets::UStructToChildProperties)
            : Read<uintptr_t>(structObj + Offsets::UStructToChildren);
    }

    inline uintptr_t GetNextProperty(uintptr_t prop) {
        return Offsets::useFField ? FField::getNext(prop) : UField::getNext(prop);
    }

    inline std::string GetPropClassName(uintptr_t prop) {
        return Offsets::useFField ? FField::getClassName(prop) : UObject::getClassName(prop);
    }

    inline std::string GetPropName(uintptr_t prop) {
        return Offsets::useFField ? FField::getName(prop) : UObject::getName(prop);
    }

    inline bool FindPropertyOffsets(const CoreObjectsCache& core) {
        uintptr_t sColor = core.FindStruct("Color");
        uintptr_t sVector = core.FindStruct("Vector");

        if (sColor) {
            uintptr_t f0 = GetFirstProperty(sColor);
            uintptr_t f1 = f0 ? GetNextProperty(f0) : 0;
            uintptr_t f2 = f1 ? GetNextProperty(f1) : 0;
            uintptr_t f3 = f2 ? GetNextProperty(f2) : 0;

            uintptr_t v0 = sVector ? GetFirstProperty(sVector) : 0;
            uintptr_t v1 = v0 ? GetNextProperty(v0) : 0;

            if (f0 && f1 && f2 && f3) {
                for (uintptr_t off = 0x28; off <= 0x60; off += 4) {
                    int32_t e0 = Read<int32_t>(f0 + off);
                    int32_t e1 = Read<int32_t>(f1 + off);
                    int32_t ve = v0 ? Read<int32_t>(v0 + off) : 4;
                    if (e0 == 1 && e1 == 1 && (ve == 4 || ve == 8)) {
                        Offsets::UPropertyToElementSize = off;
                        break;
                    }
                }

                for (uintptr_t off = Offsets::UPropertyToElementSize + 4; off <= 0x70; off += 4) {
                    int32_t o0 = Read<int32_t>(f0 + off);
                    int32_t o1 = Read<int32_t>(f1 + off);
                    int32_t o2 = Read<int32_t>(f2 + off);
                    int32_t o3 = Read<int32_t>(f3 + off);
                    int32_t vo0 = v0 ? Read<int32_t>(v0 + off) : 0;
                    int32_t vo1 = v1 ? Read<int32_t>(v1 + off) : 4;
                    if (o0 == 0 && o1 == 1 && o2 == 2 && o3 == 3 && vo0 == 0 && (vo1 == 4 || vo1 == 8)) {
                        Offsets::UPropertyToOffsetInternal = off;
                        break;
                    }
                }
            }
        }

        bool foundFlags = false;
        for (uintptr_t clsObj : core.AllStructsAndClasses) {
            if (foundFlags) break;
            uintptr_t child = UStruct::getChildren(clsObj);
            int guard = 0;
            while (IsCanonicalUserAddress(child) && guard++ < 128) {
                if (UObject::getClassName(child) == "Function") {
                    uintptr_t p = GetFirstProperty(child);
                    uintptr_t nonRet = 0, ret = 0;
                    int pGuard = 0;
                    while (IsCanonicalUserAddress(p) && pGuard++ < 32) {
                        if (GetPropName(p) == "ReturnValue") {
                            ret = p;
                        } else if (!nonRet) {
                            nonRet = p;
                        }
                        p = GetNextProperty(p);
                    }
                    if (ret && nonRet) {
                        for (uintptr_t off = Offsets::UPropertyToElementSize + 4; off < Offsets::UPropertyToOffsetInternal; off += 4) {
                            uint64_t fRet = Read<uint64_t>(ret + off);
                            uint64_t fNon = Read<uint64_t>(nonRet + off);
                            if ((fRet & 0x480ULL) == 0x480ULL && (fNon & 0x400ULL) == 0 && (fNon & 0x80ULL) == 0x80ULL) {
                                Offsets::UPropertyToPropertyFlags = off;
                                foundFlags = true;
                                break;
                            }
                        }
                    }
                }
                if (foundFlags) break;
                child = UField::getNext(child);
            }
        }

        bool foundBool = false, foundObj = false, foundStruct = false, foundArr = false;
        bool foundClass = false, foundMap = false, foundSet = false, foundIface = false;
        bool foundEnumProp = false, foundByteEnum = false;

        for (uintptr_t s : core.AllStructsAndClasses) {
            if (foundBool && foundObj && foundStruct && foundArr && foundClass && foundMap && foundSet && foundIface && foundEnumProp && foundByteEnum) {
                break;
            }
            uintptr_t p = GetFirstProperty(s);
            int guard = 0;
            while (IsCanonicalUserAddress(p) && guard++ < 256) {
                std::string cname = GetPropClassName(p);

                if (!foundBool && cname == "BoolProperty") {
                    for (uintptr_t off = Offsets::UPropertyToOffsetInternal + 0x10; off <= 0x98; off += 4) {
                        uint8_t fieldSize = Read<uint8_t>(p + off);
                        uint8_t byteOff = Read<uint8_t>(p + off + 1);
                        uint8_t byteMask = Read<uint8_t>(p + off + 2);
                        uint8_t fieldMask = Read<uint8_t>(p + off + 3);

                        bool isPow2 = byteMask != 0 && (byteMask & (byteMask - 1)) == 0;
                        if (fieldSize == 1 && byteOff < 16 && isPow2 && (fieldMask == byteMask || fieldMask == 0xFF)) {
                            Offsets::UBoolPropertyToFieldSize = off;
                            Offsets::SyncBoolPropertyDerivedOffsets();
                            foundBool = true;
                            break;
                        }
                    }
                }
                else if (!foundObj && cname == "ObjectProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        uintptr_t target = Read<uintptr_t>(p + off);
                        if (core.ObjectSet.count(target) && UObject::getClassName(target) == "Class") {
                            Offsets::UObjectPropertyToPropertyClass = off;
                            foundObj = true;
                            break;
                        }
                    }
                }
                else if (!foundStruct && cname == "StructProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        uintptr_t target = Read<uintptr_t>(p + off);
                        if (core.ObjectSet.count(target) && UObject::getClassName(target) == "ScriptStruct") {
                            Offsets::UStructPropertyToStruct = off;
                            foundStruct = true;
                            break;
                        }
                    }
                }
                else if (!foundArr && cname == "ArrayProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        uintptr_t inner = Read<uintptr_t>(p + off);
                        if (IsCanonicalUserAddress(inner) && (core.ObjectSet.count(inner) == 0) == Offsets::useFField) {
                            std::string ic = GetPropClassName(inner);
                            if (ic.find("Property") != std::string::npos) {
                                Offsets::UArrayPropertyToInnerProperty = off;
                                foundArr = true;
                                break;
                            }
                        }
                    }
                }
                else if (!foundClass && cname == "ClassProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        if (off == Offsets::UObjectPropertyToPropertyClass) continue;
                        uintptr_t meta = Read<uintptr_t>(p + off);
                        if (core.ObjectSet.count(meta) && UObject::getClassName(meta) == "Class") {
                            Offsets::UClassPropertyToMetaClass = off;
                            foundClass = true;
                            break;
                        }
                    }
                }
                else if (!foundMap && cname == "MapProperty") {
                    for (uintptr_t off = 0x60; off <= 0x90; off += 8) {
                        uintptr_t k = Read<uintptr_t>(p + off);
                        uintptr_t v = Read<uintptr_t>(p + off + 8);
                        if (IsCanonicalUserAddress(k) && IsCanonicalUserAddress(v)) {
                            std::string kc = GetPropClassName(k);
                            std::string vc = GetPropClassName(v);
                            if (kc.find("Property") != std::string::npos && vc.find("Property") != std::string::npos) {
                                Offsets::UMapPropertyToKeyProp = off;
                                Offsets::UMapPropertyToValueProp = off + 8;
                                foundMap = true;
                                break;
                            }
                        }
                    }
                }
                else if (!foundSet && cname == "SetProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        uintptr_t elem = Read<uintptr_t>(p + off);
                        if (IsCanonicalUserAddress(elem)) {
                            std::string ec = GetPropClassName(elem);
                            if (ec.find("Property") != std::string::npos) {
                                Offsets::USetPropertyToElementProp = off;
                                foundSet = true;
                                break;
                            }
                        }
                    }
                }
                else if (!foundIface && cname == "InterfaceProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        uintptr_t iface = Read<uintptr_t>(p + off);
                        if (core.ObjectSet.count(iface) && UObject::getClassName(iface) == "Class") {
                            Offsets::UInterfacePropertyToUInterface = off;
                            foundIface = true;
                            break;
                        }
                    }
                }
                else if (!foundEnumProp && cname == "EnumProperty") {
                    for (uintptr_t off = 0x60; off <= 0x90; off += 8) {
                        uintptr_t under = Read<uintptr_t>(p + off);
                        uintptr_t enm = Read<uintptr_t>(p + off + 8);
                        if (IsCanonicalUserAddress(under) && core.ObjectSet.count(enm) && UObject::getClassName(enm) == "Enum") {
                            std::string uc = GetPropClassName(under);
                            if (uc.find("Property") != std::string::npos) {
                                Offsets::UEnumPropertyToUnderlyingProp = off;
                                Offsets::UEnumPropertyToEnum = off + 8;
                                foundEnumProp = true;
                                break;
                            }
                        }
                    }
                }
                else if (!foundByteEnum && cname == "ByteProperty") {
                    for (uintptr_t off = 0x60; off <= 0x98; off += 8) {
                        uintptr_t enm = Read<uintptr_t>(p + off);
                        if (core.ObjectSet.count(enm) && UObject::getClassName(enm) == "Enum") {
                            Offsets::UBytePropertyToEnum = off;
                            foundByteEnum = true;
                            break;
                        }
                    }
                }

                p = GetNextProperty(p);
            }
        }

        return true;
    }

    inline bool FindFunctionAndEnumOffsets(const ModuleImage& img, const CoreObjectsCache& core) {
        std::vector<uintptr_t> nativeFuncs;
        for (const char* clsName : { "Actor", "KismetSystemLibrary", "KismetMathLibrary", "GameplayStatics" }) {
            uintptr_t cls = core.FindClass(clsName);
            if (!cls) continue;
            uintptr_t child = UStruct::getChildren(cls);
            int guard = 0;
            while (IsCanonicalUserAddress(child) && guard++ < 128 && nativeFuncs.size() < 8) {
                if (UObject::getClassName(child) == "Function") {
                    nativeFuncs.push_back(child);
                }
                child = UField::getNext(child);
            }
        }

        if (!nativeFuncs.empty()) {
            for (uintptr_t off = Offsets::UStructToSize + 8; off <= 0x160; off += 8) {
                int hits = 0;
                for (uintptr_t fn : nativeFuncs) {
                    uintptr_t execPtr = Read<uintptr_t>(fn + off);
                    if (img.IsInCodeSection(execPtr)) {
                        hits++;
                    }
                }
                if (hits >= 2 || (nativeFuncs.size() == 1 && hits == 1)) {
                    Offsets::UFunctionToFunc = off;
                    for (uintptr_t fOff = Offsets::UStructToSize + 4; fOff < off; fOff += 4) {
                        int flagHits = 0;
                        for (uintptr_t fn : nativeFuncs) {
                            uintptr_t execPtr = Read<uintptr_t>(fn + off);
                            if (!img.IsInCodeSection(execPtr)) continue;
                            uint32_t flags = Read<uint32_t>(fn + fOff);
                            if ((flags & 0x400u) == 0x400u && flags != 0xFFFFFFFFu) {
                                flagHits++;
                            }
                        }
                        if (flagHits >= 2 || (nativeFuncs.size() == 1 && flagHits == 1)) {
                            Offsets::UFunctionToFunctionFlags = fOff;
                            break;
                        }
                    }
                    break;
                }
            }
        }

        uintptr_t probeEnum = core.FindEnum("ENetRole");
        if (!probeEnum) probeEnum = core.FindEnum("EAxis");
        if (!probeEnum && !core.AllEnums.empty()) {
            for (uintptr_t e : core.AllEnums) {
                if (IsCanonicalUserAddress(e)) {
                    probeEnum = e;
                    break;
                }
            }
        }

        if (probeEnum) {
            bool foundEnum = false;
            for (uintptr_t off = 0x30; off <= 0x70; off += 8) {
                uintptr_t data = Read<uintptr_t>(probeEnum + off);
                int32_t count = Read<int32_t>(probeEnum + off + 8);
                int32_t max = Read<int32_t>(probeEnum + off + 12);
                if (!IsCanonicalUserAddress(data) || count <= 1 || count > 512 || max < count || max > 1024) continue;

                for (uintptr_t entrySz : { uintptr_t(16), uintptr_t(24) }) {
                    uint32_t n0 = Read<uint32_t>(data);
                    uint32_t n1 = Read<uint32_t>(data + entrySz);
                    std::string s0 = GetNameFromFName(n0);
                    std::string s1 = GetNameFromFName(n1);
                    if (s0 != "None" && s1 != "None" && s0 != s1 &&
                        (s0.find("::") != std::string::npos || s1.find("::") != std::string::npos || IsLikelyNameChar(s0[0]))) {
                        Offsets::UEnumToNames = off;
                        Offsets::UEnumEntrySize = entrySz;
                        foundEnum = true;
                        break;
                    }
                }
                if (foundEnum) break;
            }
        }

        return true;
    }

    inline bool FindGWorldAndWorldOffsets(ModuleImage& img, const CoreObjectsCache& core) {
        uintptr_t clsWorld = core.FindClass("World");
        uintptr_t clsLevel = core.FindClass("Level");
        uintptr_t clsActor = core.FindClass("Actor");
        if (!clsWorld) return false;

        uintptr_t worldObj = 0;
        for (auto& sec : img.Sections) {
            if (!(sec.Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            if (sec.Name == ".rsrc" || sec.Name == ".reloc" || sec.Name == ".pdata") continue;
            if (!img.ReadSectionData(sec) || sec.Data.size() < 8) continue;

            for (size_t off = 0; off + 8 <= sec.Data.size(); off += 8) {
                uintptr_t cand = 0;
                std::memcpy(&cand, sec.Data.data() + off, sizeof(uintptr_t));
                if (!core.ObjectSet.count(cand)) continue;
                if (UObject::getClassPrivate(cand) == clsWorld) {
                    Offsets::GWorld = sec.VirtualAddress + off;
                    worldObj = cand;
                    break;
                }
            }
            if (worldObj) break;
        }

        if (!worldObj) {
            return false;
        }

        uintptr_t levelObj = 0;
        if (clsLevel) {
            for (uintptr_t off = 0x20; off <= 0x80; off += 8) {
                uintptr_t cand = Read<uintptr_t>(worldObj + off);
                if (core.ObjectSet.count(cand) && UObject::getClassPrivate(cand) == clsLevel) {
                    Offsets::UWorldToPersistentLevel = off;
                    levelObj = cand;
                    break;
                }
            }
        }

        if (levelObj && clsActor) {
            for (uintptr_t off = 0x60; off <= 0x120; off += 8) {
                uintptr_t data = Read<uintptr_t>(levelObj + off);
                int32_t count = Read<int32_t>(levelObj + off + 8);
                int32_t max = Read<int32_t>(levelObj + off + 12);
                if (!IsCanonicalUserAddress(data) || count <= 0 || count > 100000 || max < count || max > 200000) continue;

                uintptr_t firstActor = Read<uintptr_t>(data);
                if (core.ObjectSet.count(firstActor) && UObject::IsA(firstActor, clsActor)) {
                    Offsets::ULevelToAActors = off;
                    Offsets::ULevelToAActorsCount = off + 8;
                    break;
                }
            }
        }

        return true;
    }

    inline bool FindProcessEvent(const ModuleImage& img, const CoreObjectsCache& core) {
        uintptr_t sampleObj = 0;
        if (Offsets::GWorld) {
            sampleObj = Read<uintptr_t>(Memory.ModuleBase + Offsets::GWorld);
        }
        if (!UObject::isValid(sampleObj)) {
            sampleObj = core.FindClass("Object");
        }
        if (!IsCanonicalUserAddress(sampleObj)) return false;

        uintptr_t vtable = Read<uintptr_t>(sampleObj);
        if (!IsCanonicalUserAddress(vtable)) return false;

        std::vector<uintptr_t> entries = ReadArray<uintptr_t>(vtable, 110);
        if (entries.size() < 80) return false;

        const uint32_t flagsOff = static_cast<uint32_t>(Offsets::UFunctionToFunctionFlags);
        uint8_t flagsBytes[4]{};
        std::memcpy(flagsBytes, &flagsOff, 4);

        for (int32_t idx = 35; idx < static_cast<int32_t>(entries.size()); ++idx) {
            uintptr_t fnAddr = entries[idx];
            if (!img.IsInCodeSection(fnAddr)) continue;

            uint8_t code[0x160]{};
            if (!ReadBytes(fnAddr, code, sizeof(code))) continue;

            bool hasFlagsOff = false;
            bool hasFuncNative = false;
            for (size_t i = 0; i + 4 <= sizeof(code); ++i) {
                if (std::memcmp(code + i, flagsBytes, 4) == 0) {
                    hasFlagsOff = true;
                }
                if (code[i] == 0x00 && code[i + 1] == 0x04 && code[i + 2] == 0x00 && code[i + 3] == 0x00) {
                    hasFuncNative = true;
                }
            }

            if (hasFlagsOff && hasFuncNative) {
                Offsets::ProcessEventIdx = idx;
                Offsets::ProcessEventAddress = fnAddr - Memory.ModuleBase;
                return true;
            }
        }

        return false;
    }

    inline bool FindAll() {
        std::cout << "[*] Resolving offsets..." << std::endl;
        ModuleImage img;
        if (!img.Load()) {
            std::cout << "[!] Failed to read target module" << std::endl;
            return false;
        }

        if (!FindFNamePool(img)) return false;
        if (!FindGUObjectArray(img)) return false;

        CoreObjectsCache core;
        core.Build();
        if (core.AllObjects.empty()) {
            std::cout << "[!] No objects found" << std::endl;
            return false;
        }

        FindUStructAndFieldOffsets(core);
        FindPropertyOffsets(core);
        FindFunctionAndEnumOffsets(img, core);
        FindGWorldAndWorldOffsets(img, core);
        FindProcessEvent(img, core);

        std::cout << "[+] Offsets resolved." << std::endl;
        return true;
    }

}
