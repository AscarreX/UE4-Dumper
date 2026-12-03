#pragma once

#include "PropertyFlags.h"
#include "OffsetFinder.h"
#include "SDKGenerator.h"

inline void DumpBlocks(uintptr_t FNamePool, UINT32 blockId, UINT32 blockSize, int& count, std::ofstream& Dump) {
    uintptr_t It = Read<uintptr_t>(FNamePool + Offsets::FNamePoolToBlocks + (static_cast<uintptr_t>(blockId) * Offsets::PointerSize));
    if (!IsCanonicalUserAddress(It)) return;

    uintptr_t End = It + blockSize - Offsets::FNameEntryToString;
    UINT32 Block = blockId;
    UINT16 Offset = 0;
    while (It < End) {
        uintptr_t FNameEntry = It;
        UINT16 FNameEntryHeader = Read<UINT16>(FNameEntry + Offsets::FNameEntryHeader);
        int StrLength = static_cast<int>(FNameEntryHeader >> Offsets::FNameEntryToLenBit);
        if (StrLength > 0) {
            bool wide = (FNameEntryHeader & 1) != 0;

            if (StrLength < 250) {
                UINT32 key = (Block << 16 | Offset);
                uintptr_t StrPtr = FNameEntry + Offsets::FNameEntryToString;

                std::string Names = wide ? WideStr::getString(StrPtr, StrLength) : ReadStringNew(StrPtr, static_cast<size_t>(StrLength));

                if (Offsets::isXorDecrypt) {
                    Dump << (wide ? "Wide \n" : "") << "[" << count << "]: " << DecryptXorCypher(Names) << " | Offset - 0x" << std::hex << key << std::dec << " | Length - " << StrLength << "\n";
                } else {
                    Dump << (wide ? "Wide \n" : "") << "[" << count << "]: " << Names << " | Offset - 0x" << std::hex << key << std::dec << " | Length - " << StrLength << "\n";
                }
                count++;
            }

            UINT16 bytes = static_cast<UINT16>(Offsets::FNameEntryToString + StrLength * (wide ? sizeof(wchar_t) : sizeof(char)));
            uintptr_t aligned = (bytes + Offsets::FNameStride - 1u) & ~(Offsets::FNameStride - 1u);
            Offset = static_cast<UINT16>(Offset + (aligned / Offsets::FNameStride));
            It += aligned;
        } else {
            break;
        }
    }
}

inline void DumpStrings(const std::string& out) {
    int count = 0;
    std::cout << "\n[*] Dumping Strings from FName..." << std::endl;
    std::ofstream Dump(out + "/FNameStrings.txt", std::ofstream::out);
    if (Dump.is_open()) {
        if (Offsets::isUE423) {
            uintptr_t FNamePool = (Memory.ModuleBase + Offsets::GNames) + Offsets::GNamesToFNamePool;

            UINT32 BlockSize = static_cast<UINT32>(Offsets::FNameStride * 65536);
            UINT32 CurrentBlock = Read<UINT32>(FNamePool + Offsets::FNamePoolToCurrentBlock);
            UINT32 CurrentByteCursor = Read<UINT32>(FNamePool + Offsets::FNamePoolToCurrentByteCursor);

            for (UINT32 BlockIdx = 0; BlockIdx < CurrentBlock; ++BlockIdx) {
                DumpBlocks(FNamePool, BlockIdx, BlockSize, count, Dump);
            }

            DumpBlocks(FNamePool, CurrentBlock, CurrentByteCursor, count, Dump);
        } else {
            for (UINT32 i = 0; i < 170000; i++) {
                std::string s = GetNameFromFName(i);
                if (!s.empty() && s != "None") {
                    if (Offsets::isXorDecrypt) {
                        Dump << "[" << count << "]: " << DecryptXorCypher(s) << "\n";
                    } else {
                        Dump << "[" << count << "]: " << s << "\n";
                    }
                    count++;
                }
            }
        }
        Dump.close();
    }
    std::cout << "[+] Dumped " << count << " Strings -> " << out << "\\FNameStrings.txt\n" << std::endl;
}

inline void DumpObjects(const std::string& out) {
    int Count = 0;
    std::cout << "\n[*] Dumping Objects from GUObjectArray..." << std::endl;
    std::ofstream Dump(out + "/Objects.txt", std::ofstream::out);
    if (Dump.is_open()) {
        auto objects = ReadAllObjectsBulk();
        for (size_t i = 0; i < objects.size(); i++) {
            uintptr_t ObjectPointer = objects[i];
            if (!UObject::isValid(ObjectPointer)) continue;
            Dump << "[0x" << std::hex << i <<
                "]: Name: " << UObject::getName(ObjectPointer) <<
                " | Class: " << UObject::getClassName(ObjectPointer) <<
                " | ObjectPtr: 0x" << std::hex << ObjectPointer <<
                " | ClassPtr: 0x" << std::hex << UObject::getClassPrivate(ObjectPointer) << "\n";
            Count++;
        }
        Dump.close();
    }
    std::cout << "[+] Dumped " << Count << " Objects -> " << out << "\\Objects.txt\n" << std::endl;
}

inline void DumpSDK(const std::string& out) {
    std::cout << "\n[*] Dumping SDK.txt using GUObjectArray..." << std::endl;
    ResetScannedStructs();
    std::ofstream Dump(out + "/SDK.txt", std::ofstream::out);

    if (Dump.is_open()) {
        auto objects = ReadAllObjectsBulk();
        for (uintptr_t ObjectPointer : objects) {
            if (!UObject::isValid(ObjectPointer)) continue;
            DumpStructures(Dump, UObject::getClassPrivate(ObjectPointer));
        }
        Dump.close();
    }
    std::cout << "[+] Dumped SDK.txt -> " << out << "\\SDK.txt\n" << std::endl;
}

inline void DumpSDKW(const std::string& out) {
    std::cout << "\n[*] Dumping SDKW.txt using GWorld..." << std::endl;
    ResetScannedStructs();
    std::ofstream Dump(out + "/SDKW.txt", std::ofstream::out);
    if (Dump.is_open()) {
        uintptr_t GWorld = Read<uintptr_t>(Memory.ModuleBase + Offsets::GWorld);
        if (!UObject::isValid(GWorld)) {
            std::cout << "[!] GWorld is Invalid..." << std::endl;
            return;
        }

        DumpStructures(Dump, UObject::getClassPrivate(GWorld));

        uintptr_t PersistentLevel = Read<uintptr_t>(GWorld + Offsets::UWorldToPersistentLevel);
        uintptr_t AActors = Read<uintptr_t>(PersistentLevel + Offsets::ULevelToAActors);
        int AActorsCount = Read<int>(PersistentLevel + Offsets::ULevelToAActorsCount);
        if (AActorsCount > 0 && AActorsCount < 100000) {
            for (int i = 0; i < AActorsCount; i++) {
                uintptr_t Base = Read<uintptr_t>(AActors + (static_cast<uintptr_t>(i) * Offsets::PointerSize));
                if (UObject::isValid(Base)) {
                    DumpStructures(Dump, UObject::getClassPrivate(Base));
                }
            }
        }
        Dump.close();
    }
    std::cout << "[+] Dumped SDKW.txt -> " << out << "\\SDKW.txt\n" << std::endl;
}

inline void DumpActors(const std::string& out) {
    int count = 0;
    std::cout << "\n[*] Dumping Actors from GWorld..." << std::endl;
    std::ofstream Dump(out + "/ActorsDump.txt", std::ofstream::out);
    if (Dump.is_open()) {
        uintptr_t GWorld = Read<uintptr_t>(Memory.ModuleBase + Offsets::GWorld);
        if (!UObject::isValid(GWorld)) {
            std::cout << "[!] GWorld is Invalid..." << std::endl;
            return;
        }

        uintptr_t PersistentLevel = Read<uintptr_t>(GWorld + Offsets::UWorldToPersistentLevel);
        uintptr_t AActors = Read<uintptr_t>(PersistentLevel + Offsets::ULevelToAActors);
        int AActorsCount = Read<int>(PersistentLevel + Offsets::ULevelToAActorsCount);

        if (AActorsCount > 0 && AActorsCount < 100000) {
            for (int i = 0; i < AActorsCount; i++) {
                uintptr_t Base = Read<uintptr_t>(AActors + (static_cast<uintptr_t>(i) * Offsets::PointerSize));
                if (UObject::isValid(Base)) {
                    Dump << "[" << count << "]: Name - " << UObject::getName(Base) << ", Address - 0x" << std::hex << Base << std::dec << "\n";
                    count++;
                }
            }
        }
        Dump.close();
    }
    std::cout << "[+] Dumped " << count << " Actors -> " << out << "\\ActorsDump.txt\n" << std::endl;
}

inline int32_t FindReflectedPropOffset(const std::vector<uintptr_t>& objects, const std::string& structName, const std::string& propName, int32_t fallback) {
    for (uintptr_t obj : objects) {
        if (!UObject::isValid(obj)) continue;
        std::string cname = UObject::getClassName(obj);
        if ((cname == "Class" || cname == "ScriptStruct") && UObject::getName(obj) == structName) {
            uintptr_t p = Offsets::useFField ? UStruct::getChildProperties(obj) : UStruct::getChildren(obj);
            int guard = 0;
            while (IsCanonicalUserAddress(p) && guard++ < 512) {
                std::string pn = Offsets::useFField ? FField::getName(p) : UObject::getName(p);
                if (pn == propName) {
                    int32_t off = UProperty::getOffset(p);
                    if (off >= 0) return off;
                }
                p = Offsets::useFField ? FField::getNext(p) : UField::getNext(p);
            }
            break;
        }
    }
    return fallback;
}

inline int32_t FindPropOffsetOnClassChain(uintptr_t cls, const std::string& propName, int32_t fallback = -1) {
    uintptr_t cur = cls;
    int clsGuard = 0;
    while (IsCanonicalUserAddress(cur) && clsGuard++ < 64) {
        uintptr_t p = Offsets::useFField ? UStruct::getChildProperties(cur) : UStruct::getChildren(cur);
        int guard = 0;
        while (IsCanonicalUserAddress(p) && guard++ < 512) {
            std::string pn = Offsets::useFField ? FField::getName(p) : UObject::getName(p);
            if (pn == propName) {
                return UProperty::getOffset(p);
            }
            p = Offsets::useFField ? FField::getNext(p) : UField::getNext(p);
        }
        cur = UStruct::getSuperClass(cur);
    }
    return fallback;
}

inline bool IsValidBoneNameStr(const std::string& name) {
    if (name.empty() || name == "None") return false;
    for (unsigned char c : name) {
        if (c < 0x20 || c > 0x7E) return false;
    }
    return true;
}

struct BoneEntry {
    int32_t Index = 0;
    std::string Name;
    int32_t ParentIndex = -1;
};

struct SocketEntry {
    std::string SocketName;
    std::string BoneName;
};

inline bool TryReadRefSkeletonAt(uintptr_t dataPtr, int32_t count, size_t stride, std::vector<BoneEntry>& outBones) {
    if (!IsCanonicalUserAddress(dataPtr) || count < 1 || count > 1024) return false;
    if (stride < 8 || stride > 32) return false;

    std::vector<uint8_t> buf(static_cast<size_t>(count) * stride);
    if (!ReadBytes(dataPtr, buf.data(), buf.size())) return false;

    size_t parentOff = stride - 4;
    int32_t rootParent = 0;
    std::memcpy(&rootParent, buf.data() + parentOff, 4);
    if (rootParent != -1) return false;

    uint32_t rootNameIdx = 0;
    std::memcpy(&rootNameIdx, buf.data(), 4);
    std::string rootName = GetNameFromFName(rootNameIdx);
    if (!IsValidBoneNameStr(rootName)) return false;

    if (count >= 2) {
        int32_t p1 = -99;
        std::memcpy(&p1, buf.data() + stride + parentOff, 4);
        if (p1 < -1 || p1 >= count) return false;
        uint32_t n1Idx = 0;
        std::memcpy(&n1Idx, buf.data() + stride, 4);
        if (!IsValidBoneNameStr(GetNameFromFName(n1Idx))) return false;
    }

    std::vector<BoneEntry> bones;
    bones.reserve(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        size_t base = static_cast<size_t>(i) * stride;
        uint32_t nameIdx = 0;
        int32_t parentIdx = -1;
        std::memcpy(&nameIdx, buf.data() + base, 4);
        std::memcpy(&parentIdx, buf.data() + base + parentOff, 4);
        if (parentIdx < -1 || parentIdx >= count) return false;

        std::string bName = GetNameFromFName(nameIdx);
        if (!IsValidBoneNameStr(bName)) return false;
        bones.push_back({ i, std::move(bName), parentIdx });
    }

    outBones = std::move(bones);
    return true;
}

inline bool ExtractBonesUniversal(uintptr_t meshOrSkeleton, uintptr_t& cachedOffset, size_t& cachedStride, std::vector<BoneEntry>& outBones) {
    if (!IsCanonicalUserAddress(meshOrSkeleton)) return false;

    if (cachedOffset != 0 && cachedStride != 0) {
        uintptr_t data1 = Read<uintptr_t>(meshOrSkeleton + cachedOffset);
        int32_t count1 = Read<int32_t>(meshOrSkeleton + cachedOffset + 8);
        int32_t max1 = Read<int32_t>(meshOrSkeleton + cachedOffset + 12);
        uintptr_t data2 = Read<uintptr_t>(meshOrSkeleton + cachedOffset + 0x10);
        int32_t count2 = Read<int32_t>(meshOrSkeleton + cachedOffset + 0x18);
        if (IsCanonicalUserAddress(data1) && IsCanonicalUserAddress(data2) &&
            count1 >= 2 && count1 <= 1024 && max1 >= count1 && count2 == count1) {
            if (TryReadRefSkeletonAt(data1, count1, cachedStride, outBones)) {
                return true;
            }
        }
    }

    constexpr uintptr_t scanStart = 0x40;
    constexpr size_t scanSize = 0x440;
    std::vector<uint8_t> mem(scanSize, 0);
    size_t readLen = 0;
    if (!ReadBytesPartial(meshOrSkeleton + scanStart, mem.data(), scanSize, &readLen) || readLen < 0x30) {
        return false;
    }

    for (size_t off = 0; off + 0x20 <= readLen; off += 8) {
        uintptr_t data1 = 0, data2 = 0;
        int32_t count1 = 0, max1 = 0, count2 = 0, max2 = 0;
        std::memcpy(&data1, mem.data() + off, 8);
        std::memcpy(&count1, mem.data() + off + 8, 4);
        std::memcpy(&max1, mem.data() + off + 12, 4);
        std::memcpy(&data2, mem.data() + off + 0x10, 8);
        std::memcpy(&count2, mem.data() + off + 0x18, 4);
        std::memcpy(&max2, mem.data() + off + 0x1C, 4);

        if (!IsCanonicalUserAddress(data1) || !IsCanonicalUserAddress(data2)) continue;
        if (count1 < 2 || count1 > 1024 || max1 < count1 || max1 > 4096) continue;
        if (count2 != count1 || max2 < count2 || max2 > 4096) continue;

        for (size_t stride : { size_t(12), size_t(16), size_t(8) }) {
            if (TryReadRefSkeletonAt(data1, count1, stride, outBones)) {
                cachedOffset = scanStart + off;
                cachedStride = stride;
                return true;
            }
        }
    }
    return false;
}

inline std::vector<SocketEntry> ExtractSocketsUniversal(uintptr_t skeletonOrMesh, int32_t offSockets, int32_t offSocketName, int32_t offBoneName) {
    std::vector<SocketEntry> out;
    if (!IsCanonicalUserAddress(skeletonOrMesh) || offSockets < 0 || offSocketName < 0 || offBoneName < 0) return out;

    uintptr_t socketsData = Read<uintptr_t>(skeletonOrMesh + offSockets);
    int32_t socketCount = Read<int32_t>(skeletonOrMesh + offSockets + 8);
    int32_t socketMax = Read<int32_t>(skeletonOrMesh + offSockets + 12);
    if (!IsCanonicalUserAddress(socketsData) || socketCount <= 0 || socketCount > 2048 || socketMax < socketCount) return out;

    auto socketPtrs = ReadArray<uintptr_t>(socketsData, static_cast<size_t>(socketCount));
    for (uintptr_t sock : socketPtrs) {
        if (!IsCanonicalUserAddress(sock)) continue;
        std::string sName = GetNameFromFName(Read<uint32_t>(sock + offSocketName));
        std::string bName = GetNameFromFName(Read<uint32_t>(sock + offBoneName));
        if (IsValidBoneNameStr(bName) || IsValidBoneNameStr(sName)) {
            out.push_back({ sName, bName });
        }
    }
    return out;
}

inline uintptr_t FindSkinnedMeshComponentOnActor(uintptr_t actorObj, uintptr_t clsSkinnedMeshComp, int32_t offAttachChildren) {
    if (!UObject::isValid(actorObj) || !clsSkinnedMeshComp) return 0;

    uintptr_t actorCls = UObject::getClassPrivate(actorObj);
    int32_t offMesh = FindPropOffsetOnClassChain(actorCls, "Mesh", -1);
    if (offMesh >= 0) {
        uintptr_t comp = Read<uintptr_t>(actorObj + offMesh);
        if (UObject::isValid(comp) && UObject::IsA(comp, clsSkinnedMeshComp)) {
            return comp;
        }
    }

    uintptr_t cur = actorCls;
    int clsGuard = 0;
    while (IsCanonicalUserAddress(cur) && clsGuard++ < 64) {
        uintptr_t p = Offsets::useFField ? UStruct::getChildProperties(cur) : UStruct::getChildren(cur);
        int guard = 0;
        while (IsCanonicalUserAddress(p) && guard++ < 512) {
            std::string cname = Offsets::useFField ? FField::getClassName(p) : UObject::getClassName(p);
            if (cname == "ObjectProperty" || cname == "ObjectPtrProperty") {
                uintptr_t propCls = UObjectProperty::getPropertyClass(p);
                if (IsCanonicalUserAddress(propCls) && UStruct::isChildOf(propCls, clsSkinnedMeshComp)) {
                    int32_t off = UProperty::getOffset(p);
                    if (off >= 0) {
                        uintptr_t comp = Read<uintptr_t>(actorObj + off);
                        if (UObject::isValid(comp) && UObject::IsA(comp, clsSkinnedMeshComp)) {
                            return comp;
                        }
                    }
                }
            }
            p = Offsets::useFField ? FField::getNext(p) : UField::getNext(p);
        }
        cur = UStruct::getSuperClass(cur);
    }

    if (offAttachChildren >= 0) {
        int32_t offRoot = FindPropOffsetOnClassChain(actorCls, "RootComponent", -1);
        if (offRoot >= 0) {
            uintptr_t root = Read<uintptr_t>(actorObj + offRoot);
            if (UObject::isValid(root)) {
                if (UObject::IsA(root, clsSkinnedMeshComp)) return root;
                uintptr_t childArr = Read<uintptr_t>(root + offAttachChildren);
                int32_t childCnt = Read<int32_t>(root + offAttachChildren + 8);
                if (IsCanonicalUserAddress(childArr) && childCnt > 0 && childCnt < 256) {
                    auto children = ReadArray<uintptr_t>(childArr, static_cast<size_t>(childCnt));
                    for (uintptr_t ch : children) {
                        if (UObject::isValid(ch) && UObject::IsA(ch, clsSkinnedMeshComp)) {
                            return ch;
                        }
                    }
                }
            }
        }
    }
    return 0;
}

inline void BonesDump(const std::string& out) {
    std::cout << "\n[*] Dumping Bones..." << std::endl;
    std::ofstream Dump(out + "/BonesDump.txt", std::ofstream::out);
    if (!Dump.is_open()) {
        std::cout << "[!] Failed to open BonesDump.txt" << std::endl;
        return;
    }

    auto objects = ReadAllObjectsBulk();
    if (objects.empty()) {
        std::cout << "[!] No objects in GUObjectArray" << std::endl;
        Dump.close();
        return;
    }

    uintptr_t clsSkinnedMeshComp = 0;
    uintptr_t clsSkeletalMesh = 0;
    uintptr_t clsSkinnedAsset = 0;
    uintptr_t clsSkeleton = 0;
    std::vector<uintptr_t> skeletalMeshObjs;
    std::vector<uintptr_t> skeletonObjs;

    for (uintptr_t obj : objects) {
        if (!UObject::isValid(obj)) continue;
        std::string clsName = UObject::getClassName(obj);
        std::string objName = UObject::getName(obj);
        if (clsName == "Class") {
            if (objName == "SkinnedMeshComponent") clsSkinnedMeshComp = obj;
            else if (objName == "SkeletalMesh") clsSkeletalMesh = obj;
            else if (objName == "SkinnedAsset") clsSkinnedAsset = obj;
            else if (objName == "Skeleton") clsSkeleton = obj;
        }
    }

    for (uintptr_t obj : objects) {
        if (!UObject::isValid(obj)) continue;
        std::string objName = UObject::getName(obj);
        if (objName.find("Default__") == 0) continue;
        if (clsSkeletalMesh && UObject::IsA(obj, clsSkeletalMesh)) {
            skeletalMeshObjs.push_back(obj);
        } else if (clsSkeleton && UObject::IsA(obj, clsSkeleton)) {
            skeletonObjs.push_back(obj);
        }
    }

    int32_t offGameInstance = FindReflectedPropOffset(objects, "World", "OwningGameInstance", -1);
    int32_t offLocalPlayers = FindReflectedPropOffset(objects, "GameInstance", "LocalPlayers", -1);
    int32_t offPlayerController = FindReflectedPropOffset(objects, "Player", "PlayerController", -1);
    int32_t offAckPawn = FindReflectedPropOffset(objects, "PlayerController", "AcknowledgedPawn", -1);
    int32_t offAttachChildren = FindReflectedPropOffset(objects, "SceneComponent", "AttachChildren", -1);

    int32_t offSkelMesh = FindReflectedPropOffset(objects, "SkinnedMeshComponent", "SkeletalMesh", -1);
    if (offSkelMesh < 0) offSkelMesh = FindReflectedPropOffset(objects, "SkinnedMeshComponent", "SkinnedAsset", -1);
    int32_t offSkeleton = FindReflectedPropOffset(objects, "SkeletalMesh", "Skeleton", -1);
    if (offSkeleton < 0 && clsSkinnedAsset) offSkeleton = FindReflectedPropOffset(objects, "SkinnedAsset", "Skeleton", -1);

    int32_t offSkelSockets = FindReflectedPropOffset(objects, "Skeleton", "Sockets", -1);
    int32_t offMeshSockets = FindReflectedPropOffset(objects, "SkeletalMesh", "Sockets", -1);
    int32_t offSocketName = FindReflectedPropOffset(objects, "SkeletalMeshSocket", "SocketName", 0x28);
    int32_t offBoneName = FindReflectedPropOffset(objects, "SkeletalMeshSocket", "BoneName", 0x30);

    std::unordered_set<uintptr_t> dumpedAssets;
    uintptr_t cachedMeshRefSkelOff = 0, cachedSkelRefSkelOff = 0;
    size_t cachedMeshBoneStride = 0, cachedSkelBoneStride = 0;

    int totalAssetsDumped = 0;
    int totalBonesDumped = 0;

    auto dumpAsset = [&](const std::string& tag, uintptr_t meshObj, uintptr_t skelObj) {
        uintptr_t primaryKey = meshObj ? meshObj : skelObj;
        if (!primaryKey || dumpedAssets.count(primaryKey)) return;
        dumpedAssets.insert(primaryKey);
        if (skelObj) dumpedAssets.insert(skelObj);

        std::vector<BoneEntry> bones;
        if (meshObj) {
            ExtractBonesUniversal(meshObj, cachedMeshRefSkelOff, cachedMeshBoneStride, bones);
        }
        if (bones.empty() && skelObj) {
            ExtractBonesUniversal(skelObj, cachedSkelRefSkelOff, cachedSkelBoneStride, bones);
        }

        std::vector<SocketEntry> sockets;
        if (skelObj && offSkelSockets >= 0) {
            sockets = ExtractSocketsUniversal(skelObj, offSkelSockets, offSocketName, offBoneName);
        }
        if (sockets.empty() && meshObj && offMeshSockets >= 0) {
            sockets = ExtractSocketsUniversal(meshObj, offMeshSockets, offSocketName, offBoneName);
        }

        if (bones.empty() && sockets.empty()) return;

        totalAssetsDumped++;
        totalBonesDumped += static_cast<int>(bones.size());

        std::string assetName = meshObj ? UObject::getName(meshObj) : UObject::getName(skelObj);
        Dump << "=== " << tag << ": " << assetName << " ===\n";
        Dump << "Bones: " << bones.size() << " | Sockets: " << sockets.size() << "\n";
        for (const auto& b : bones) {
            std::string parentName = (b.ParentIndex >= 0 && b.ParentIndex < static_cast<int32_t>(bones.size()))
                ? bones[b.ParentIndex].Name
                : "Root";
            Dump << std::left << "[ID: " << std::setw(3) << b.Index << "] "
                 << std::setw(40) << b.Name
                 << "| Parent: " << std::setw(3) << b.ParentIndex << " (" << parentName << ")\n";
        }
        for (const auto& s : sockets) {
            Dump << "[Socket] " << std::setw(35) << s.SocketName << " -> Bone: " << s.BoneName << "\n";
        }
        Dump << "\n";
    };

    uintptr_t GWorld = Offsets::GWorld ? Read<uintptr_t>(Memory.ModuleBase + Offsets::GWorld) : 0;
    if (UObject::isValid(GWorld) && clsSkinnedMeshComp && offSkelMesh >= 0) {
        if (offGameInstance >= 0 && offLocalPlayers >= 0 && offPlayerController >= 0 && offAckPawn >= 0) {
            uintptr_t gi = Read<uintptr_t>(GWorld + offGameInstance);
            uintptr_t lpArr = IsCanonicalUserAddress(gi) ? Read<uintptr_t>(gi + offLocalPlayers) : 0;
            uintptr_t lp0 = IsCanonicalUserAddress(lpArr) ? Read<uintptr_t>(lpArr) : 0;
            uintptr_t pc = IsCanonicalUserAddress(lp0) ? Read<uintptr_t>(lp0 + offPlayerController) : 0;
            uintptr_t pawn = IsCanonicalUserAddress(pc) ? Read<uintptr_t>(pc + offAckPawn) : 0;
            if (UObject::isValid(pawn)) {
                uintptr_t meshComp = FindSkinnedMeshComponentOnActor(pawn, clsSkinnedMeshComp, offAttachChildren);
                if (meshComp) {
                    uintptr_t skMesh = Read<uintptr_t>(meshComp + offSkelMesh);
                    uintptr_t skel = (UObject::isValid(skMesh) && offSkeleton >= 0) ? Read<uintptr_t>(skMesh + offSkeleton) : 0;
                    dumpAsset("LocalPawn (" + UObject::getName(pawn) + ")", UObject::isValid(skMesh) ? skMesh : 0, UObject::isValid(skel) ? skel : 0);
                }
            }
        }

        uintptr_t level = Read<uintptr_t>(GWorld + Offsets::UWorldToPersistentLevel);
        uintptr_t actors = IsCanonicalUserAddress(level) ? Read<uintptr_t>(level + Offsets::ULevelToAActors) : 0;
        int32_t actorCount = IsCanonicalUserAddress(level) ? Read<int32_t>(level + Offsets::ULevelToAActorsCount) : 0;
        if (IsCanonicalUserAddress(actors) && actorCount > 0 && actorCount < 100000) {
            auto actorPtrs = ReadArray<uintptr_t>(actors, static_cast<size_t>(actorCount));
            for (uintptr_t actor : actorPtrs) {
                if (!UObject::isValid(actor)) continue;
                uintptr_t meshComp = FindSkinnedMeshComponentOnActor(actor, clsSkinnedMeshComp, offAttachChildren);
                if (!meshComp) continue;
                uintptr_t skMesh = Read<uintptr_t>(meshComp + offSkelMesh);
                uintptr_t skel = (UObject::isValid(skMesh) && offSkeleton >= 0) ? Read<uintptr_t>(skMesh + offSkeleton) : 0;
                dumpAsset("WorldActor (" + UObject::getName(actor) + ")", UObject::isValid(skMesh) ? skMesh : 0, UObject::isValid(skel) ? skel : 0);
            }
        }
    }

    for (uintptr_t skMesh : skeletalMeshObjs) {
        uintptr_t skel = (offSkeleton >= 0) ? Read<uintptr_t>(skMesh + offSkeleton) : 0;
        dumpAsset("SkeletalMesh", skMesh, UObject::isValid(skel) ? skel : 0);
    }

    for (uintptr_t skel : skeletonObjs) {
        dumpAsset("Skeleton", 0, skel);
    }

    Dump.close();
    std::cout << "[+] Dumped " << totalBonesDumped << " Bones across " << totalAssetsDumped
              << " SkeletalMeshes/Skeletons -> " << out << "\\BonesDump.txt\n" << std::endl;
}

inline void DumpInternalSDK(const std::string& out) {
    SDKGen::Generator gen;
    gen.Run(out);
}

inline void DumpAll(const std::string& out) {
    std::cout << "\n[*] Dumping all outputs (TXT + Internal C++ SDK)..." << std::endl;
    Offsets::SaveToFile(out + "\\OffsetsDump.txt");
    DumpStrings(out);
    DumpObjects(out);
    DumpSDK(out);
    DumpSDKW(out);
    DumpActors(out);
    BonesDump(out);
    DumpInternalSDK(out);
    std::cout << "[+] Dumped all outputs -> " << out << "\n" << std::endl;
}
