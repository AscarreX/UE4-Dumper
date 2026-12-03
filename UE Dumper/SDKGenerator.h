#pragma once

#include "Structures.h"

namespace SDKGen {

    constexpr uint64_t CPF_Parm           = 0x0000000000000080ULL;
    constexpr uint64_t CPF_OutParm        = 0x0000000000000100ULL;
    constexpr uint64_t CPF_ReturnParm     = 0x0000000000000400ULL;
    constexpr uint64_t CPF_ConstParm      = 0x0000000000000002ULL;
    constexpr uint64_t CPF_ReferenceParm  = 0x0000000008000000ULL;

    constexpr uint32_t FUNC_Static        = 0x00002000u;
    constexpr uint32_t FUNC_Native        = 0x00000400u;
    constexpr uint32_t FUNC_Const         = 0x40000000u;

    struct IRProperty {
        std::string RawName;
        std::string CppName;
        std::string ClassName;
        std::string CppType;
        int32_t Offset = 0;
        int32_t ElementSize = 0;
        uint64_t Flags = 0;

        bool IsBitfield = false;
        uint8_t ByteOffset = 0;
        uint8_t ByteMask = 0;
        uint8_t FieldMask = 0;
        int BitIndex = 0;

        uintptr_t HardStructDep = 0;
        std::vector<uintptr_t> SoftClassDeps;
        std::vector<uintptr_t> EnumDeps;
        bool IsPointerOrPrimitive = false;
        bool IsReturnParam = false;
        bool IsOutParam = false;
        bool IsConstParam = false;
    };

    struct IRFunction {
        uintptr_t Address = 0;
        uintptr_t ExecFunc = 0;
        uint32_t Flags = 0;
        int32_t ParamsSize = 0;
        std::string RawName;
        std::string CppName;
        std::vector<IRProperty> Params;
    };

    struct IRStruct {
        uintptr_t Address = 0;
        uintptr_t PackageAddr = 0;
        uintptr_t SuperAddr = 0;
        std::string RawName;
        std::string CppName;
        bool IsClass = false;
        bool IsActorChild = false;
        int32_t Size = 0;
        int32_t MinAlignment = 1;
        std::vector<IRProperty> Properties;
        std::vector<IRFunction> Functions;
    };

    struct IREnum {
        uintptr_t Address = 0;
        uintptr_t PackageAddr = 0;
        std::string RawName;
        std::string CppName;
        std::string UnderlyingType = "uint8";
        std::vector<std::pair<std::string, int64_t>> Entries;
    };

    struct IRPackage {
        uintptr_t Address = 0;
        std::string RawName;
        std::string CleanName;
        std::vector<uintptr_t> EnumAddrs;
        std::vector<uintptr_t> StructAddrs;
        std::vector<uintptr_t> ClassAddrs;
        std::unordered_set<uintptr_t> StructIncludePkgDeps;
        std::unordered_set<uintptr_t> ClassIncludePkgDeps;
    };

    struct DetectedSizes {
        int32_t FTextSize = 0x18;
        int32_t SoftObjectPtrSize = 0x28;
        int32_t DelegateSize = 0x10;
        int32_t MulticastInlineDelegateSize = 0x10;
        int32_t MulticastSparseDelegateSize = 0x1;
        int32_t FieldPathSize = 0x20;
    };

    inline std::string ToHex(uint64_t val, int width = 0) {
        std::ostringstream ss;
        ss << std::hex << std::uppercase;
        if (width > 0) ss << std::setw(width) << std::setfill('0');
        ss << val;
        return ss.str();
    }

    inline std::string SanitizeIdentifier(const std::string& raw, bool allowPrefixDigit = false) {
        std::string out;
        out.reserve(raw.size() + 2);
        for (unsigned char ch : raw) {
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '_') {
                out.push_back(static_cast<char>(ch));
            } else {
                out.push_back('_');
            }
        }
        if (out.empty()) out = "_Unnamed";
        if (!allowPrefixDigit && std::isdigit(static_cast<unsigned char>(out[0]))) {
            out.insert(out.begin(), '_');
        }

        static const std::unordered_set<std::string> reserved = {
            "alignas", "alignof", "and", "and_eq", "asm", "auto", "bitand", "bitor",
            "bool", "break", "case", "catch", "char", "char8_t", "char16_t", "char32_t",
            "class", "compl", "concept", "const", "consteval", "constexpr", "constinit",
            "const_cast", "continue", "co_await", "co_return", "co_yield", "decltype",
            "default", "delete", "do", "double", "dynamic_cast", "else", "enum",
            "explicit", "export", "extern", "false", "float", "for", "friend", "goto",
            "if", "inline", "int", "long", "mutable", "namespace", "new", "noexcept",
            "not", "not_eq", "nullptr", "operator", "or", "or_eq", "private", "protected",
            "public", "register", "reinterpret_cast", "requires", "return", "short",
            "signed", "sizeof", "static", "static_assert", "static_cast", "struct",
            "switch", "template", "this", "thread_local", "throw", "true", "try",
            "typedef", "typeid", "typename", "union", "unsigned", "using", "virtual",
            "void", "volatile", "wchar_t", "while", "xor", "xor_eq", "override", "final",
            "NULL", "TRUE", "FALSE", "IN", "OUT", "OPTIONAL", "NEAR", "FAR", "min", "max",
            "interface", "GetObject", "SendMessage", "FindWindow", "CreateFile",
            "DeleteFile", "CopyFile", "MoveFile", "GetClassName", "GetUserName",
            "DrawText", "PlaySound", "Yield", "ERROR", "IGNORE", "TRANSPARENT",
            "ABSOLUTE", "RELATIVE", "RGB", "DOMAIN", "WAIT_TIMEOUT", "StaticClass",
            "GetDefaultObj", "ProcessEvent", "ReturnValue", "Parms", "Func", "Clss"
        };

        if (reserved.count(out)) {
            out += "_";
        }
        return out;
    }

    inline std::string ExtractCleanPackageName(const std::string& rawPkgName) {
        std::string s = rawPkgName;
        auto slash = s.find_last_of('/');
        if (slash != std::string::npos) {
            s = s.substr(slash + 1);
        }
        return SanitizeIdentifier(s);
    }

    inline int BitIndexFromMask(uint8_t mask) {
        for (int i = 0; i < 8; ++i) {
            if ((mask & (1u << i)) != 0) return i;
        }
        return 0;
    }

    class Generator {
    public:
        std::unordered_map<uintptr_t, IRPackage> Packages;
        std::unordered_map<uintptr_t, IRStruct> Structs;
        std::unordered_map<uintptr_t, IREnum> Enums;
        std::vector<uintptr_t> SortedPackageOrder;
        DetectedSizes Sizes;

        bool Run(const std::string& baseOutDir) {
            std::cout << "\n[*] Dumping Internal C++ SDK..." << std::endl;
            Packages.clear();
            Structs.clear();
            Enums.clear();
            SortedPackageOrder.clear();

            std::vector<uintptr_t> allObjects = ReadAllObjectsBulk();
            if (allObjects.empty()) {
                std::cout << "[!] No UObjects available in GUObjectArray!" << std::endl;
                return false;
            }

            std::cout << "[*] Scanning " << allObjects.size() << " UObjects..." << std::endl;
            CollectObjects(allObjects);
            if (Structs.empty()) {
                std::cout << "[!] Collected 0 structs/classes. Check offsets." << std::endl;
                return false;
            }

            ResolveAllTypes();
            BuildDependencyGraph();

            std::string sdkRoot = baseOutDir + "\\SDK";
            std::string sdkSub = sdkRoot + "\\SDK";
            fs::create_directories(sdkSub);

            EmitSupportHeaders(sdkRoot, sdkSub);
            EmitPackages(sdkSub);
            EmitMasterHeader(sdkRoot);

            std::cout << "[+] Dumped Internal C++ SDK (" << Packages.size() << " packages, "
                      << Structs.size() << " classes/structs, "
                      << Enums.size() << " enums) -> " << sdkRoot << "\n" << std::endl;
            return true;
        }

    private:
        uintptr_t m_ActorClass = 0;
        uintptr_t m_ObjectClass = 0;

        uintptr_t GetFirstProp(uintptr_t structObj) const {
            return Offsets::useFField
                ? Read<uintptr_t>(structObj + Offsets::UStructToChildProperties)
                : Read<uintptr_t>(structObj + Offsets::UStructToChildren);
        }

        uintptr_t GetNextProp(uintptr_t prop) const {
            return Offsets::useFField ? FField::getNext(prop) : UField::getNext(prop);
        }

        std::string GetPropName(uintptr_t prop) const {
            return Offsets::useFField ? FField::getName(prop) : UObject::getName(prop);
        }

        std::string GetPropClass(uintptr_t prop) const {
            return Offsets::useFField ? FField::getClassName(prop) : UObject::getClassName(prop);
        }

        uintptr_t EnsurePackage(uintptr_t pkgObj) {
            if (!IsCanonicalUserAddress(pkgObj)) return 0;
            auto it = Packages.find(pkgObj);
            if (it != Packages.end()) return pkgObj;

            IRPackage pkg;
            pkg.Address = pkgObj;
            pkg.RawName = UObject::getName(pkgObj);
            pkg.CleanName = ExtractCleanPackageName(pkg.RawName);

            std::string baseClean = pkg.CleanName;
            int suffix = 0;
            while (true) {
                bool clash = false;
                for (const auto& [addr, existing] : Packages) {
                    if (_stricmp(existing.CleanName.c_str(), pkg.CleanName.c_str()) == 0) {
                        clash = true;
                        break;
                    }
                }
                if (!clash) break;
                pkg.CleanName = baseClean + "_" + std::to_string(++suffix);
            }

            Packages.emplace(pkgObj, std::move(pkg));
            return pkgObj;
        }

        void CollectObjects(const std::vector<uintptr_t>& allObjects) {
            for (uintptr_t obj : allObjects) {
                if (!UObject::isValid(obj)) continue;
                std::string clsName = UObject::getClassName(obj);
                if (clsName == "Class") {
                    std::string name = UObject::getName(obj);
                    if (name == "Actor") m_ActorClass = obj;
                    else if (name == "Object") m_ObjectClass = obj;
                }
                if (m_ActorClass && m_ObjectClass) break;
            }

            std::unordered_set<std::string> usedTypeNames;

            auto makeUniqueTypeName = [&](const std::string& candidate) -> std::string {
                std::string name = candidate;
                int idx = 0;
                while (usedTypeNames.count(name)) {
                    name = candidate + "_" + std::to_string(++idx);
                }
                usedTypeNames.insert(name);
                return name;
            };

            for (uintptr_t obj : allObjects) {
                if (!UObject::isValid(obj)) continue;
                std::string clsName = UObject::getClassName(obj);
                std::string rawName = UObject::getName(obj);
                if (rawName.empty() || rawName == "None") continue;
                if (rawName.find("Default__") == 0) continue;

                uintptr_t pkgObj = UObject::getPackageObject(obj);
                if (!IsCanonicalUserAddress(pkgObj)) continue;

                if (clsName == "Enum") {
                    EnsurePackage(pkgObj);
                    IREnum enm;
                    enm.Address = obj;
                    enm.PackageAddr = pkgObj;
                    enm.RawName = rawName;
                    std::string base = SanitizeIdentifier(rawName);
                    if (base[0] != 'E') base = "E" + base;
                    enm.CppName = makeUniqueTypeName(base);
                    enm.Entries = ReadEnumEntries(obj, enm.UnderlyingType);
                    Enums.emplace(obj, std::move(enm));
                    Packages[pkgObj].EnumAddrs.push_back(obj);
                } else if (clsName == "ScriptStruct" || clsName == "Class") {
                    EnsurePackage(pkgObj);
                    IRStruct st;
                    st.Address = obj;
                    st.PackageAddr = pkgObj;
                    st.SuperAddr = UStruct::getSuperClass(obj);
                    st.RawName = rawName;
                    st.IsClass = (clsName == "Class");
                    st.IsActorChild = st.IsClass && m_ActorClass && UStruct::isChildOf(obj, m_ActorClass);
                    st.Size = std::max<int32_t>(0, UStruct::getPropertiesSize(obj));
                    st.MinAlignment = std::max<int32_t>(1, UStruct::getMinAlignment(obj));

                    std::string clean = SanitizeIdentifier(rawName);
                    std::string prefix = st.IsClass ? (st.IsActorChild ? "A" : "U") : "F";
                    if (!st.IsClass && clean.size() >= 2 && clean[0] == 'F' && clean[1] == '_') {
                        prefix = "";
                    }
                    st.CppName = makeUniqueTypeName(prefix + clean);

                    CollectStructMembers(st);
                    Structs.emplace(obj, std::move(st));
                    if (st.IsClass) {
                        Packages[pkgObj].ClassAddrs.push_back(obj);
                    } else {
                        Packages[pkgObj].StructAddrs.push_back(obj);
                    }
                }
            }
        }

        std::vector<std::pair<std::string, int64_t>> ReadEnumEntries(uintptr_t enumObj, std::string& outUnderlying) {
            auto rawEntries = UEnum::getNames(enumObj);
            std::vector<std::pair<std::string, int64_t>> out;
            std::unordered_set<std::string> usedNames;

            int64_t minVal = 0, maxVal = 0;
            for (const auto& [name, val] : rawEntries) {
                std::string shortName = name;
                auto col = shortName.rfind("::");
                if (col != std::string::npos) {
                    shortName = shortName.substr(col + 2);
                }
                std::string clean = SanitizeIdentifier(shortName);
                std::string unique = clean;
                int suffix = 0;
                while (usedNames.count(unique)) {
                    unique = clean + "_" + std::to_string(++suffix);
                }
                usedNames.insert(unique);
                minVal = std::min(minVal, val);
                maxVal = std::max(maxVal, val);
                out.emplace_back(unique, val);
            }

            if (minVal < 0) {
                outUnderlying = (minVal < INT32_MIN || maxVal > INT32_MAX) ? "int64" : "int32";
            } else if (maxVal <= 0xFF) {
                outUnderlying = "uint8";
            } else if (maxVal <= 0xFFFF) {
                outUnderlying = "uint16";
            } else if (maxVal <= 0xFFFFFFFFLL) {
                outUnderlying = "uint32";
            } else {
                outUnderlying = "uint64";
            }
            return out;
        }

        IRProperty ReadPropertyMeta(uintptr_t propAddr) {
            IRProperty p;
            p.RawName = GetPropName(propAddr);
            p.CppName = SanitizeIdentifier(p.RawName);
            p.ClassName = GetPropClass(propAddr);
            p.Offset = UProperty::getOffset(propAddr);
            p.ElementSize = std::max<int32_t>(0, UProperty::getElementSize(propAddr));
            p.Flags = UProperty::getPropertyFlags(propAddr);

            if (p.ClassName == "BoolProperty") {
                p.FieldMask = UBoolProperty::getFieldMask(propAddr);
                p.ByteMask = UBoolProperty::getByteMask(propAddr);
                p.ByteOffset = UBoolProperty::getByteOffset(propAddr);
                p.IsBitfield = (p.FieldMask != 0xFF && p.ByteMask != 0);
                if (p.IsBitfield) {
                    p.BitIndex = BitIndexFromMask(p.ByteMask);
                }
            } else if (p.ClassName == "TextProperty" && p.ElementSize > 0) {
                Sizes.FTextSize = p.ElementSize;
            } else if ((p.ClassName == "SoftObjectProperty" || p.ClassName == "SoftClassProperty") && p.ElementSize > 0) {
                Sizes.SoftObjectPtrSize = p.ElementSize;
            } else if (p.ClassName == "DelegateProperty" && p.ElementSize > 0) {
                Sizes.DelegateSize = p.ElementSize;
            } else if ((p.ClassName == "MulticastInlineDelegateProperty" || p.ClassName == "MulticastDelegateProperty") && p.ElementSize > 0) {
                Sizes.MulticastInlineDelegateSize = p.ElementSize;
            } else if (p.ClassName == "MulticastSparseDelegateProperty" && p.ElementSize > 0) {
                Sizes.MulticastSparseDelegateSize = p.ElementSize;
            } else if (p.ClassName == "FieldPathProperty" && p.ElementSize > 0) {
                Sizes.FieldPathSize = p.ElementSize;
            }
            return p;
        }

        void CollectStructMembers(IRStruct& st) {
            std::unordered_set<std::string> usedMembers;
            if (st.IsClass) {
                usedMembers = { "VTable", "Flags", "Index", "Class", "Name", "Outer" };
            }
            if (Offsets::useFField) {
                uintptr_t prop = UStruct::getChildProperties(st.Address);
                int guard = 0;
                while (IsCanonicalUserAddress(prop) && guard++ < 4096) {
                    IRProperty p = ReadPropertyMeta(prop);
                    p.CppType = ResolveCppType(prop, p, 0);
                    std::string base = p.CppName;
                    int dup = 0;
                    while (usedMembers.count(p.CppName)) {
                        p.CppName = base + "_" + std::to_string(++dup);
                    }
                    usedMembers.insert(p.CppName);
                    st.Properties.push_back(std::move(p));
                    prop = FField::getNext(prop);
                }
            } else {
                uintptr_t child = UStruct::getChildren(st.Address);
                int guard = 0;
                while (IsCanonicalUserAddress(child) && guard++ < 4096) {
                    std::string cname = UObject::getClassName(child);
                    if (cname != "Function" && cname != "DelegateFunction") {
                        IRProperty p = ReadPropertyMeta(child);
                        p.CppType = ResolveCppType(child, p, 0);
                        std::string base = p.CppName;
                        int dup = 0;
                        while (usedMembers.count(p.CppName)) {
                            p.CppName = base + "_" + std::to_string(++dup);
                        }
                        usedMembers.insert(p.CppName);
                        st.Properties.push_back(std::move(p));
                    }
                    child = UField::getNext(child);
                }
            }

            if (st.IsClass) {
                uintptr_t child = UStruct::getChildren(st.Address);
                int guard = 0;
                while (IsCanonicalUserAddress(child) && guard++ < 4096) {
                    std::string cname = UObject::getClassName(child);
                    if (cname == "Function" || cname == "DelegateFunction" || cname.find("Function") == 0) {
                        IRFunction fn;
                        fn.Address = child;
                        fn.RawName = UObject::getName(child);
                        fn.CppName = SanitizeIdentifier(fn.RawName);
                        fn.Flags = static_cast<uint32_t>(UFunction::getFunctionFlags(child));
                        fn.ExecFunc = UFunction::getFunc(child);
                        fn.ParamsSize = std::max<int32_t>(0, UStruct::getPropertiesSize(child));

                        std::string baseFn = fn.CppName;
                        int dup = 0;
                        while (usedMembers.count(fn.CppName)) {
                            fn.CppName = baseFn + "_" + std::to_string(++dup);
                        }
                        usedMembers.insert(fn.CppName);

                        std::unordered_set<std::string> usedParams = { "ReturnValue", "Parms", "Func" };
                        uintptr_t param = GetFirstProp(child);
                        int pGuard = 0;
                        while (IsCanonicalUserAddress(param) && pGuard++ < 128) {
                            IRProperty prm = ReadPropertyMeta(param);
                            if ((prm.Flags & CPF_Parm) != 0 || Offsets::useFField) {
                                prm.IsReturnParam = (prm.Flags & CPF_ReturnParm) != 0;
                                prm.IsOutParam = (prm.Flags & CPF_OutParm) != 0;
                                prm.IsConstParam = (prm.Flags & CPF_ConstParm) != 0;
                                prm.CppType = ResolveCppType(param, prm, 0);
                                if (prm.IsReturnParam) {
                                    prm.CppName = "ReturnValue";
                                } else {
                                    std::string baseP = prm.CppName;
                                    int pDup = 0;
                                    while (usedParams.count(prm.CppName)) {
                                        prm.CppName = baseP + "_" + std::to_string(++pDup);
                                    }
                                    usedParams.insert(prm.CppName);
                                }
                                fn.Params.push_back(std::move(prm));
                            }
                            param = GetNextProp(param);
                        }
                        st.Functions.push_back(std::move(fn));
                    }
                    child = UField::getNext(child);
                }
            }
        }

        std::string ResolveCppType(uintptr_t propAddr, IRProperty& ownerMeta, int depth) {
            if (!IsCanonicalUserAddress(propAddr) || depth > 8) return "uint8";

            std::string cname = GetPropClass(propAddr);

            if (cname == "BoolProperty") {
                ownerMeta.IsPointerOrPrimitive = true;
                return "bool";
            }
            if (cname == "ByteProperty") {
                ownerMeta.IsPointerOrPrimitive = true;
                uintptr_t enm = UByteProperty::getEnum(propAddr);
                if (IsCanonicalUserAddress(enm) && Enums.count(enm)) {
                    ownerMeta.EnumDeps.push_back(enm);
                    return "enum class " + Enums[enm].CppName;
                }
                return "uint8";
            }
            if (cname == "Int8Property")   { ownerMeta.IsPointerOrPrimitive = true; return "int8"; }
            if (cname == "Int16Property")  { ownerMeta.IsPointerOrPrimitive = true; return "int16"; }
            if (cname == "IntProperty")    { ownerMeta.IsPointerOrPrimitive = true; return "int32"; }
            if (cname == "Int64Property")  { ownerMeta.IsPointerOrPrimitive = true; return "int64"; }
            if (cname == "UInt16Property") { ownerMeta.IsPointerOrPrimitive = true; return "uint16"; }
            if (cname == "UInt32Property" || cname == "UINT32Property") { ownerMeta.IsPointerOrPrimitive = true; return "uint32"; }
            if (cname == "UInt64Property" || cname == "UINT64Property") { ownerMeta.IsPointerOrPrimitive = true; return "uint64"; }
            if (cname == "FloatProperty")  { ownerMeta.IsPointerOrPrimitive = true; return "float"; }
            if (cname == "DoubleProperty") { ownerMeta.IsPointerOrPrimitive = true; return "double"; }
            if (cname == "StrProperty")    { return "class FString"; }
            if (cname == "TextProperty")   { return "class FText"; }
            if (cname == "NameProperty")   { ownerMeta.IsPointerOrPrimitive = true; return "class FName"; }

            if (cname == "EnumProperty") {
                ownerMeta.IsPointerOrPrimitive = true;
                uintptr_t enm = UEnumProperty::getEnum(propAddr);
                if (IsCanonicalUserAddress(enm) && Enums.count(enm)) {
                    ownerMeta.EnumDeps.push_back(enm);
                    return "enum class " + Enums[enm].CppName;
                }
                uintptr_t under = UEnumProperty::getUnderlyingProp(propAddr);
                if (IsCanonicalUserAddress(under)) {
                    IRProperty dummy;
                    return ResolveCppType(under, dummy, depth + 1);
                }
                return "uint8";
            }

            if (cname == "ObjectProperty" || cname == "ObjectPtrProperty") {
                ownerMeta.IsPointerOrPrimitive = true;
                uintptr_t cls = UObjectProperty::getPropertyClass(propAddr);
                auto it = Structs.find(cls);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(cls);
                    return "class " + it->second.CppName + "*";
                }
                return "class UObject*";
            }
            if (cname == "WeakObjectProperty") {
                uintptr_t cls = UObjectProperty::getPropertyClass(propAddr);
                auto it = Structs.find(cls);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(cls);
                    return "TWeakObjectPtr<class " + it->second.CppName + ">";
                }
                return "TWeakObjectPtr<class UObject>";
            }
            if (cname == "LazyObjectProperty") {
                uintptr_t cls = UObjectProperty::getPropertyClass(propAddr);
                auto it = Structs.find(cls);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(cls);
                    return "TLazyObjectPtr<class " + it->second.CppName + ">";
                }
                return "TLazyObjectPtr<class UObject>";
            }
            if (cname == "SoftObjectProperty" || cname == "AssetObjectProperty") {
                uintptr_t cls = UObjectProperty::getPropertyClass(propAddr);
                auto it = Structs.find(cls);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(cls);
                    return "TSoftObjectPtr<class " + it->second.CppName + ">";
                }
                return "TSoftObjectPtr<class UObject>";
            }
            if (cname == "ClassProperty" || cname == "ClassPtrProperty") {
                ownerMeta.IsPointerOrPrimitive = true;
                uintptr_t meta = UClassProperty::getMetaClass(propAddr);
                auto it = Structs.find(meta);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(meta);
                    return "TSubclassOf<class " + it->second.CppName + ">";
                }
                return "class UClass*";
            }
            if (cname == "SoftClassProperty" || cname == "AssetClassProperty") {
                uintptr_t meta = UClassProperty::getMetaClass(propAddr);
                auto it = Structs.find(meta);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(meta);
                    return "TSoftClassPtr<class " + it->second.CppName + ">";
                }
                return "TSoftClassPtr<class UObject>";
            }
            if (cname == "InterfaceProperty") {
                uintptr_t iface = UInterfaceProperty::getInterfaceClass(propAddr);
                auto it = Structs.find(iface);
                if (it != Structs.end()) {
                    ownerMeta.SoftClassDeps.push_back(iface);
                    return "TScriptInterface<class " + it->second.CppName + ">";
                }
                return "FScriptInterface";
            }
            if (cname == "StructProperty") {
                uintptr_t st = UStructProperty::getStruct(propAddr);
                auto it = Structs.find(st);
                if (it != Structs.end()) {
                    if (depth == 0) {
                        ownerMeta.HardStructDep = st;
                    } else {
                        ownerMeta.SoftClassDeps.push_back(st);
                    }
                    return "struct " + it->second.CppName;
                }
                return "uint8";
            }
            if (cname == "ArrayProperty") {
                uintptr_t inner = UArrayProperty::getInner(propAddr);
                std::string innerType = ResolveCppType(inner, ownerMeta, depth + 1);
                return "TArray<" + innerType + ">";
            }
            if (cname == "SetProperty") {
                uintptr_t elem = USetProperty::getElementProp(propAddr);
                std::string elemType = ResolveCppType(elem, ownerMeta, depth + 1);
                return "TSet<" + elemType + ">";
            }
            if (cname == "MapProperty") {
                uintptr_t k = UMapProperty::getKeyProp(propAddr);
                uintptr_t v = UMapProperty::getValueProp(propAddr);
                std::string kt = ResolveCppType(k, ownerMeta, depth + 1);
                std::string vt = ResolveCppType(v, ownerMeta, depth + 1);
                return "TMap<" + kt + ", " + vt + ">";
            }
            if (cname == "DelegateProperty") return "FScriptDelegate";
            if (cname == "MulticastInlineDelegateProperty" || cname == "MulticastDelegateProperty") return "FMulticastInlineDelegate";
            if (cname == "MulticastSparseDelegateProperty") return "FMulticastSparseDelegate";
            if (cname == "FieldPathProperty") return "FFieldPath";

            return "uint8";
        }

        void ResolveAllTypes() {
            for (auto& [addr, st] : Structs) {
                if (Offsets::useFField) {
                    uintptr_t prop = UStruct::getChildProperties(st.Address);
                    size_t idx = 0;
                    while (IsCanonicalUserAddress(prop) && idx < st.Properties.size()) {
                        st.Properties[idx].HardStructDep = 0;
                        st.Properties[idx].SoftClassDeps.clear();
                        st.Properties[idx].EnumDeps.clear();
                        st.Properties[idx].CppType = ResolveCppType(prop, st.Properties[idx], 0);
                        prop = FField::getNext(prop);
                        ++idx;
                    }
                } else {
                    uintptr_t child = UStruct::getChildren(st.Address);
                    size_t idx = 0;
                    while (IsCanonicalUserAddress(child) && idx < st.Properties.size()) {
                        std::string cname = UObject::getClassName(child);
                        if (cname != "Function" && cname != "DelegateFunction") {
                            st.Properties[idx].HardStructDep = 0;
                            st.Properties[idx].SoftClassDeps.clear();
                            st.Properties[idx].EnumDeps.clear();
                            st.Properties[idx].CppType = ResolveCppType(child, st.Properties[idx], 0);
                            ++idx;
                        }
                        child = UField::getNext(child);
                    }
                }

                for (auto& fn : st.Functions) {
                    uintptr_t param = GetFirstProp(fn.Address);
                    size_t idx = 0;
                    while (IsCanonicalUserAddress(param) && idx < fn.Params.size()) {
                        uint64_t fl = UProperty::getPropertyFlags(param);
                        if ((fl & CPF_Parm) != 0 || Offsets::useFField) {
                            fn.Params[idx].HardStructDep = 0;
                            fn.Params[idx].SoftClassDeps.clear();
                            fn.Params[idx].EnumDeps.clear();
                            fn.Params[idx].CppType = ResolveCppType(param, fn.Params[idx], 0);
                            ++idx;
                        }
                        param = GetNextProp(param);
                    }
                }
            }
        }

        void BuildDependencyGraph() {
            for (auto& [pkgAddr, pkg] : Packages) {
                for (uintptr_t sAddr : pkg.StructAddrs) {
                    const auto& st = Structs[sAddr];
                    if (st.SuperAddr && Structs.count(st.SuperAddr)) {
                        uintptr_t depPkg = Structs[st.SuperAddr].PackageAddr;
                        if (depPkg != pkgAddr) pkg.StructIncludePkgDeps.insert(depPkg);
                    }
                    for (const auto& p : st.Properties) {
                        if (p.HardStructDep && Structs.count(p.HardStructDep)) {
                            uintptr_t depPkg = Structs[p.HardStructDep].PackageAddr;
                            if (depPkg != pkgAddr) pkg.StructIncludePkgDeps.insert(depPkg);
                        }
                        for (uintptr_t e : p.EnumDeps) {
                            if (Enums.count(e)) {
                                uintptr_t depPkg = Enums[e].PackageAddr;
                                if (depPkg != pkgAddr) pkg.StructIncludePkgDeps.insert(depPkg);
                            }
                        }
                    }
                }
                for (uintptr_t cAddr : pkg.ClassAddrs) {
                    const auto& cls = Structs[cAddr];
                    if (cls.SuperAddr && Structs.count(cls.SuperAddr)) {
                        uintptr_t depPkg = Structs[cls.SuperAddr].PackageAddr;
                        if (depPkg != pkgAddr) pkg.ClassIncludePkgDeps.insert(depPkg);
                    }
                    for (const auto& p : cls.Properties) {
                        if (p.HardStructDep && Structs.count(p.HardStructDep)) {
                            uintptr_t depPkg = Structs[p.HardStructDep].PackageAddr;
                            pkg.ClassIncludePkgDeps.insert(depPkg);
                        }
                        for (uintptr_t e : p.EnumDeps) {
                            if (Enums.count(e)) {
                                uintptr_t depPkg = Enums[e].PackageAddr;
                                pkg.ClassIncludePkgDeps.insert(depPkg);
                            }
                        }
                    }
                }
            }

            std::vector<uintptr_t> allPkgs;
            allPkgs.reserve(Packages.size());
            for (const auto& [addr, pkg] : Packages) allPkgs.push_back(addr);
            std::sort(allPkgs.begin(), allPkgs.end(), [&](uintptr_t a, uintptr_t b) {
                if (Packages[a].CleanName == "CoreUObject") return true;
                if (Packages[b].CleanName == "CoreUObject") return false;
                if (Packages[a].CleanName == "Engine") return true;
                if (Packages[b].CleanName == "Engine") return false;
                return Packages[a].CleanName < Packages[b].CleanName;
            });

            std::unordered_map<uintptr_t, int> state;
            std::function<void(uintptr_t)> dfs = [&](uintptr_t pAddr) {
                int st = state[pAddr];
                if (st != 0) return;
                state[pAddr] = 1;
                const auto& pkg = Packages[pAddr];
                for (uintptr_t d : pkg.StructIncludePkgDeps) {
                    if (Packages.count(d)) dfs(d);
                }
                for (uintptr_t d : pkg.ClassIncludePkgDeps) {
                    if (Packages.count(d)) dfs(d);
                }
                state[pAddr] = 2;
                SortedPackageOrder.push_back(pAddr);
            };

            for (uintptr_t pAddr : allPkgs) dfs(pAddr);
        }

        std::vector<uintptr_t> TopoSortStructs(const std::vector<uintptr_t>& addrs, uintptr_t pkgAddr) const {
            std::unordered_set<uintptr_t> localSet(addrs.begin(), addrs.end());
            std::unordered_map<uintptr_t, int> state;
            std::vector<uintptr_t> out;
            out.reserve(addrs.size());

            std::function<void(uintptr_t)> dfs = [&](uintptr_t sAddr) {
                if (!localSet.count(sAddr) || state[sAddr] != 0) return;
                state[sAddr] = 1;
                const auto& st = Structs.at(sAddr);
                if (st.SuperAddr && localSet.count(st.SuperAddr)) {
                    dfs(st.SuperAddr);
                }
                for (const auto& p : st.Properties) {
                    if (p.HardStructDep && localSet.count(p.HardStructDep)) {
                        dfs(p.HardStructDep);
                    }
                }
                state[sAddr] = 2;
                out.push_back(sAddr);
            };

            for (uintptr_t sAddr : addrs) dfs(sAddr);
            (void)pkgAddr;
            return out;
        }

        void EmitStructBody(std::ofstream& out, const IRStruct& st, bool isClass) {
            int32_t superSize = 0;
            if (st.SuperAddr && Structs.count(st.SuperAddr)) {
                superSize = Structs.at(st.SuperAddr).Size;
            }

            std::string kw = isClass ? "class" : "struct";
            out << kw << " " << st.CppName;
            if (st.SuperAddr && Structs.count(st.SuperAddr)) {
                out << " : public " << Structs.at(st.SuperAddr).CppName;
            }
            out << "\n{\npublic:\n";

            int32_t cursor = superSize;

            if (isClass && st.RawName == "Object" && !st.SuperAddr) {
                struct NativeField {
                    int32_t off;
                    int32_t sz;
                    std::string decl;
                };
                std::vector<NativeField> nf = {
                    { 0x0, static_cast<int32_t>(sizeof(void*)), "void** VTable;" },
                    { 0x8, 4, "int32 Flags;" },
                    { static_cast<int32_t>(Offsets::UObjectToInternalIndex), 4, "int32 Index;" },
                    { static_cast<int32_t>(Offsets::UObjectToClassPrivate), static_cast<int32_t>(sizeof(void*)), "class UClass* Class;" },
                    { static_cast<int32_t>(Offsets::UObjectToFNameIndex), static_cast<int32_t>(Offsets::FNameSize), "class FName Name;" },
                    { static_cast<int32_t>(Offsets::UObjectToOuterPrivate), static_cast<int32_t>(sizeof(void*)), "class UObject* Outer;" }
                };
                std::sort(nf.begin(), nf.end(), [](const NativeField& a, const NativeField& b) { return a.off < b.off; });
                for (const auto& f : nf) {
                    if (f.off > cursor) {
                        out << "\tuint8 Pad_" << ToHex(cursor, 4) << "[0x" << ToHex(f.off - cursor) << "];\n";
                        cursor = f.off;
                    }
                    if (f.off == cursor) {
                        out << "\t" << f.decl << " // 0x" << ToHex(f.off, 4) << "(0x" << ToHex(f.sz, 4) << ")\n";
                        cursor += f.sz;
                    }
                }
            }

            std::vector<IRProperty> props = st.Properties;
            std::stable_sort(props.begin(), props.end(), [](const IRProperty& a, const IRProperty& b) {
                if (a.Offset != b.Offset) return a.Offset < b.Offset;
                return a.BitIndex < b.BitIndex;
            });

            std::vector<std::pair<std::string, int32_t>> offsetAsserts;
            size_t i = 0;
            while (i < props.size()) {
                const auto& p = props[i];
                if (p.Offset < cursor) {
                    out << "\t// Overlapping property skipped: " << p.CppType << " " << p.CppName
                        << " (Offset: 0x" << ToHex(p.Offset, 4) << ", Size: 0x" << ToHex(p.ElementSize, 4) << ")\n";
                    ++i;
                    continue;
                }

                if (p.Offset > cursor) {
                    out << "\tuint8 Pad_" << ToHex(cursor, 4) << "[0x" << ToHex(p.Offset - cursor) << "]; // 0x" << ToHex(cursor, 4) << "(0x" << ToHex(p.Offset - cursor, 4) << ")\n";
                    cursor = p.Offset;
                }

                if (p.IsBitfield) {
                    int32_t bfOffset = p.Offset;
                    int curBit = 0;
                    while (i < props.size() && props[i].IsBitfield && props[i].Offset == bfOffset) {
                        const auto& bf = props[i];
                        if (bf.BitIndex > curBit) {
                            out << "\tuint8 BitPad_" << ToHex(bfOffset, 4) << "_" << curBit
                                << " : " << (bf.BitIndex - curBit) << ";\n";
                            curBit = bf.BitIndex;
                        }
                        if (bf.BitIndex == curBit) {
                            out << "\tuint8 " << bf.CppName << " : 1; // 0x" << ToHex(bfOffset, 4)
                                << " (Bit " << bf.BitIndex << ", Mask 0x" << ToHex(bf.ByteMask, 2) << ")\n";
                            curBit++;
                        } else {
                            out << "\t// Overlapping bitfield skipped: " << bf.CppName << "\n";
                        }
                        ++i;
                    }
                    cursor += 1;
                    continue;
                }

                int32_t memberSize = p.ElementSize;
                if (p.ClassName == "StructProperty" && p.HardStructDep && Structs.count(p.HardStructDep)) {
                    int32_t stSz = Structs.at(p.HardStructDep).Size;
                    if (stSz > 0) memberSize = stSz;
                }

                if (memberSize <= 0) {
                    out << "\t// Zero-size property: " << p.CppType << " " << p.CppName << "\n";
                    ++i;
                    continue;
                }

                if (p.CppType == "uint8" && p.ClassName != "ByteProperty" && p.ClassName != "EnumProperty" && p.ElementSize > 1) {
                    out << "\tuint8 " << p.CppName << "[0x" << ToHex(p.ElementSize) << "]; // 0x" << ToHex(p.Offset, 4)
                        << "(0x" << ToHex(p.ElementSize, 4) << ") (" << p.ClassName << ")\n";
                } else {
                    out << "\t" << p.CppType << " " << p.CppName << "; // 0x" << ToHex(p.Offset, 4)
                        << "(0x" << ToHex(memberSize, 4) << ")\n";
                    offsetAsserts.emplace_back(p.CppName, p.Offset);
                }

                cursor += memberSize;
                ++i;
            }

            if (st.Size > cursor) {
                out << "\tuint8 Pad_" << ToHex(cursor, 4) << "[0x" << ToHex(st.Size - cursor) << "]; // 0x" << ToHex(cursor, 4) << "(0x" << ToHex(st.Size - cursor, 4) << ")\n";
            }

            if (isClass) {
                if (st.RawName == "Object" && !st.SuperAddr) {
                    out << "\npublic:\n";
                    out << "\tstatic class UClass* StaticClass();\n";
                    out << "\tstatic class UObject* GetDefaultObj();\n";
                    out << "\tvoid ProcessEvent(class UFunction* Function, void* Parms) const;\n";
                    out << "\tbool IsA(class UClass* CmpClass) const;\n";
                    out << "\tstatic class UObject* FindObjectImpl(const std::string& FullName);\n";
                    out << "\tstatic class UObject* FindDefaultObjectImpl(class UClass* Clss);\n";
                    out << "\tstatic class UClass* FindClassFast(const std::string& ClassName);\n";
                    out << "\ttemplate<typename T = UObject>\n\tstatic T* FindObject(const std::string& FullName) { return static_cast<T*>(FindObjectImpl(FullName)); }\n";
                    out << "\tstd::string GetName() const;\n";
                    out << "\tstd::string GetFullName() const;\n";
                } else {
                    out << "\npublic:\n";
                    out << "\tstatic class UClass* StaticClass();\n";
                    out << "\tstatic class " << st.CppName << "* GetDefaultObj();\n";
                }

                if (st.RawName == "Class") {
                    out << "\tclass UFunction* GetFunction(const std::string& ClassName, const std::string& FuncName) const;\n";
                }

                if (!st.Functions.empty()) {
                    out << "\npublic:\n";
                    for (const auto& fn : st.Functions) {
                        out << "\t" << BuildFunctionSignature(fn, "", false) << ";\n";
                    }
                }
            }

            out << "};\n";
            if (st.Size > 0) {
                out << "static_assert(sizeof(" << st.CppName << ") == 0x" << ToHex(st.Size, 4)
                    << ", \"Wrong size on " << st.CppName << "\");\n";
            }
            for (const auto& [mName, mOff] : offsetAsserts) {
                out << "static_assert(offsetof(" << st.CppName << ", " << mName << ") == 0x" << ToHex(mOff, 4)
                    << ", \"Wrong offset on " << st.CppName << "::" << mName << "\");\n";
            }
            out << "\n";
        }

        std::string BuildFunctionSignature(const IRFunction& fn, const std::string& classQualifier, bool isDefinition) const {
            std::string retType = "void";
            std::vector<std::string> paramDecls;
            for (const auto& prm : fn.Params) {
                if (prm.IsReturnParam) {
                    retType = prm.CppType;
                    continue;
                }
                if (prm.IsOutParam && !prm.IsConstParam) {
                    paramDecls.push_back(prm.CppType + "* " + prm.CppName);
                } else if (!prm.IsPointerOrPrimitive && prm.IsConstParam) {
                    paramDecls.push_back("const " + prm.CppType + "& " + prm.CppName);
                } else if (!prm.IsPointerOrPrimitive) {
                    paramDecls.push_back("const " + prm.CppType + "& " + prm.CppName);
                } else {
                    paramDecls.push_back(prm.CppType + " " + prm.CppName);
                }
            }

            bool isStatic = (fn.Flags & FUNC_Static) != 0;
            bool isConst = ((fn.Flags & FUNC_Const) != 0) && !isStatic;

            std::ostringstream ss;
            if (!isDefinition && isStatic) ss << "static ";
            ss << retType << " ";
            if (!classQualifier.empty()) ss << classQualifier << "::";
            ss << fn.CppName << "(";
            for (size_t i = 0; i < paramDecls.size(); ++i) {
                if (i > 0) ss << ", ";
                ss << paramDecls[i];
            }
            ss << ")";
            if (isConst) ss << " const";
            return ss.str();
        }

        void EmitPackages(const std::string& sdkSub) {
            for (uintptr_t pkgAddr : SortedPackageOrder) {
                const auto& pkg = Packages[pkgAddr];
                std::string prefix = sdkSub + "\\" + pkg.CleanName;

                {
                    std::ofstream out(prefix + "_structs.hpp", std::ios::out | std::ios::trunc);
                    out << "#pragma once\n\n";
                    out << "#include \"Basic.hpp\"\n";

                    std::vector<std::string> incNames;
                    for (uintptr_t depPkg : pkg.StructIncludePkgDeps) {
                        if (Packages.count(depPkg)) incNames.push_back(Packages[depPkg].CleanName);
                    }
                    std::sort(incNames.begin(), incNames.end());
                    for (const auto& inc : incNames) {
                        out << "#include \"" << inc << "_structs.hpp\"\n";
                    }
                    out << "\nnamespace SDK\n{\n\n";

                    std::unordered_set<std::string> fwdClasses, fwdStructs;
                    for (uintptr_t sAddr : pkg.StructAddrs) {
                        for (const auto& p : Structs[sAddr].Properties) {
                            for (uintptr_t dep : p.SoftClassDeps) {
                                if (Structs.count(dep)) {
                                    if (Structs[dep].IsClass) fwdClasses.insert(Structs[dep].CppName);
                                    else fwdStructs.insert(Structs[dep].CppName);
                                }
                            }
                        }
                    }
                    for (const auto& fc : fwdClasses) out << "class " << fc << ";\n";
                    for (const auto& fsName : fwdStructs) out << "struct " << fsName << ";\n";
                    if (!fwdClasses.empty() || !fwdStructs.empty()) out << "\n";

                    for (uintptr_t eAddr : pkg.EnumAddrs) {
                        const auto& enm = Enums[eAddr];
                        out << "enum class " << enm.CppName << " : " << enm.UnderlyingType << "\n{\n";
                        for (size_t i = 0; i < enm.Entries.size(); ++i) {
                            out << "\t" << enm.Entries[i].first << " = " << enm.Entries[i].second;
                            if (i + 1 < enm.Entries.size()) out << ",";
                            out << "\n";
                        }
                        out << "};\n\n";
                    }

                    out << "#pragma pack(push, 0x1)\n";
                    for (uintptr_t sAddr : TopoSortStructs(pkg.StructAddrs, pkgAddr)) {
                        EmitStructBody(out, Structs[sAddr], false);
                    }
                    out << "#pragma pack(pop)\n";
                    out << "\n} // namespace SDK\n";
                }

                {
                    std::ofstream out(prefix + "_classes.hpp", std::ios::out | std::ios::trunc);
                    out << "#pragma once\n\n";
                    out << "#include \"Basic.hpp\"\n";
                    out << "#include \"" << pkg.CleanName << "_structs.hpp\"\n";

                    std::vector<std::string> incStructs, incClasses;
                    for (uintptr_t depPkg : pkg.ClassIncludePkgDeps) {
                        if (Packages.count(depPkg)) {
                            incStructs.push_back(Packages[depPkg].CleanName);
                            incClasses.push_back(Packages[depPkg].CleanName);
                        }
                    }
                    std::sort(incStructs.begin(), incStructs.end());
                    std::sort(incClasses.begin(), incClasses.end());
                    for (const auto& inc : incStructs) {
                        if (inc != pkg.CleanName) {
                            out << "#include \"" << inc << "_structs.hpp\"\n";
                        }
                    }
                    for (const auto& inc : incClasses) {
                        if (inc != pkg.CleanName) {
                            out << "#include \"" << inc << "_classes.hpp\"\n";
                        }
                    }
                    out << "\nnamespace SDK\n{\n\n";

                    std::unordered_set<std::string> fwdClasses, fwdStructs;
                    for (uintptr_t cAddr : pkg.ClassAddrs) {
                        const auto& cls = Structs[cAddr];
                        for (const auto& p : cls.Properties) {
                            for (uintptr_t dep : p.SoftClassDeps) {
                                if (Structs.count(dep)) {
                                    if (Structs[dep].IsClass) fwdClasses.insert(Structs[dep].CppName);
                                    else fwdStructs.insert(Structs[dep].CppName);
                                }
                            }
                        }
                        for (const auto& fn : cls.Functions) {
                            for (const auto& prm : fn.Params) {
                                for (uintptr_t dep : prm.SoftClassDeps) {
                                    if (Structs.count(dep)) {
                                        if (Structs[dep].IsClass) fwdClasses.insert(Structs[dep].CppName);
                                        else fwdStructs.insert(Structs[dep].CppName);
                                    }
                                }
                            }
                        }
                    }
                    for (const auto& fc : fwdClasses) out << "class " << fc << ";\n";
                    for (const auto& fsName : fwdStructs) out << "struct " << fsName << ";\n";
                    if (!fwdClasses.empty() || !fwdStructs.empty()) out << "\n";

                    out << "#pragma pack(push, 0x1)\n";
                    for (uintptr_t cAddr : TopoSortStructs(pkg.ClassAddrs, pkgAddr)) {
                        EmitStructBody(out, Structs[cAddr], true);
                    }
                    out << "#pragma pack(pop)\n";
                    out << "\n} // namespace SDK\n";
                }

                if (!pkg.ClassAddrs.empty()) {
                    bool hasAnyFunctions = false;
                    for (uintptr_t cAddr : pkg.ClassAddrs) {
                        if (!Structs[cAddr].Functions.empty()) {
                            hasAnyFunctions = true;
                            break;
                        }
                    }

                    if (hasAnyFunctions) {
                        std::ofstream pOut(prefix + "_parameters.hpp", std::ios::out | std::ios::trunc);
                        pOut << "#pragma once\n\n";
                        pOut << "#include \"Basic.hpp\"\n";
                        pOut << "#include \"" << pkg.CleanName << "_classes.hpp\"\n";
                        std::unordered_set<std::string> extraParamStructIncludes;
                        for (uintptr_t cAddr : pkg.ClassAddrs) {
                            for (const auto& fn : Structs[cAddr].Functions) {
                                for (const auto& prm : fn.Params) {
                                    if (prm.HardStructDep && Structs.count(prm.HardStructDep)) {
                                        uintptr_t depPkg = Structs[prm.HardStructDep].PackageAddr;
                                        if (Packages.count(depPkg)) extraParamStructIncludes.insert(Packages[depPkg].CleanName);
                                    }
                                    for (uintptr_t e : prm.EnumDeps) {
                                        if (Enums.count(e) && Packages.count(Enums[e].PackageAddr)) {
                                            extraParamStructIncludes.insert(Packages[Enums[e].PackageAddr].CleanName);
                                        }
                                    }
                                }
                            }
                        }
                        for (const auto& inc : extraParamStructIncludes) {
                            if (inc != pkg.CleanName) {
                                pOut << "#include \"" << inc << "_structs.hpp\"\n";
                            }
                        }
                        pOut << "\nnamespace SDK::Params\n{\n\n#pragma pack(push, 0x1)\n\n";

                        for (uintptr_t cAddr : pkg.ClassAddrs) {
                            const auto& cls = Structs[cAddr];
                            for (const auto& fn : cls.Functions) {
                                pOut << "struct " << cls.CppName << "_" << fn.CppName << " final\n{\npublic:\n";
                                std::vector<IRProperty> params = fn.Params;
                                std::stable_sort(params.begin(), params.end(), [](const IRProperty& a, const IRProperty& b) {
                                    if (a.Offset != b.Offset) return a.Offset < b.Offset;
                                    return a.BitIndex < b.BitIndex;
                                });

                                int32_t cursor = 0;
                                size_t i = 0;
                                while (i < params.size()) {
                                    const auto& prm = params[i];
                                    if (prm.Offset < cursor) {
                                        ++i;
                                        continue;
                                    }
                                    if (prm.Offset > cursor) {
                                        pOut << "\tuint8 Pad_" << ToHex(cursor, 4) << "[0x" << ToHex(prm.Offset - cursor) << "];\n";
                                        cursor = prm.Offset;
                                    }
                                    int32_t sz = prm.ElementSize;
                                    if (prm.ClassName == "StructProperty" && prm.HardStructDep && Structs.count(prm.HardStructDep)) {
                                        if (Structs[prm.HardStructDep].Size > 0) sz = Structs[prm.HardStructDep].Size;
                                    }
                                    if (sz <= 0) { ++i; continue; }
                                    if (prm.CppType == "uint8" && prm.ClassName != "ByteProperty" && prm.ClassName != "EnumProperty" && prm.ElementSize > 1) {
                                        pOut << "\tuint8 " << prm.CppName << "[0x" << ToHex(prm.ElementSize) << "];\n";
                                    } else {
                                        pOut << "\t" << prm.CppType << " " << prm.CppName << ";\n";
                                    }
                                    cursor += sz;
                                    ++i;
                                }
                                if (fn.ParamsSize > cursor) {
                                    pOut << "\tuint8 Pad_" << ToHex(cursor, 4) << "[0x" << ToHex(fn.ParamsSize - cursor) << "];\n";
                                }
                                pOut << "};\n";
                                if (fn.ParamsSize > 0) {
                                    pOut << "static_assert(sizeof(" << cls.CppName << "_" << fn.CppName << ") == 0x"
                                         << ToHex(fn.ParamsSize, 4) << ", \"Wrong size on " << cls.CppName << "_" << fn.CppName << "\");\n";
                                }
                                pOut << "\n";
                            }
                        }

                        pOut << "#pragma pack(pop)\n\n} // namespace SDK::Params\n";
                    }

                    std::ofstream fOut(prefix + "_functions.cpp", std::ios::out | std::ios::trunc);
                    fOut << "#include \"Basic.hpp\"\n";
                    fOut << "#include \"" << pkg.CleanName << "_classes.hpp\"\n";
                    if (hasAnyFunctions) {
                        fOut << "#include \"" << pkg.CleanName << "_parameters.hpp\"\n";
                    }
                    fOut << "\nnamespace SDK\n{\n\n";

                    for (uintptr_t cAddr : pkg.ClassAddrs) {
                        const auto& cls = Structs[cAddr];
                        if (!(cls.RawName == "Object" && !cls.SuperAddr)) {
                            fOut << "class UClass* " << cls.CppName << "::StaticClass()\n{\n"
                                 << "\tstatic class UClass* Clss = nullptr;\n"
                                 << "\tif (!Clss)\n"
                                 << "\t\tClss = UObject::FindClassFast(\"" << cls.RawName << "\");\n"
                                 << "\treturn Clss;\n}\n\n";

                            fOut << "class " << cls.CppName << "* " << cls.CppName << "::GetDefaultObj()\n{\n"
                                 << "\treturn static_cast<class " << cls.CppName << "*>(UObject::FindDefaultObjectImpl(StaticClass()));\n}\n\n";
                        }

                        for (const auto& fn : cls.Functions) {
                            fOut << BuildFunctionSignature(fn, cls.CppName, true) << "\n{\n";
                            fOut << "\tstatic class UFunction* Func = nullptr;\n";
                            fOut << "\tif (!Func)\n";
                            fOut << "\t\tFunc = StaticClass()->GetFunction(\"" << cls.RawName << "\", \"" << fn.RawName << "\");\n\n";
                            fOut << "\tParams::" << cls.CppName << "_" << fn.CppName << " Parms{};\n";

                            for (const auto& prm : fn.Params) {
                                if (prm.IsReturnParam) continue;
                                if (prm.IsOutParam && !prm.IsConstParam) {
                                } else {
                                    fOut << "\tParms." << prm.CppName << " = " << prm.CppName << ";\n";
                                }
                            }

                            bool isStatic = (fn.Flags & FUNC_Static) != 0;
                            if (isStatic) {
                                fOut << "\n\tGetDefaultObj()->ProcessEvent(Func, &Parms);\n";
                            } else {
                                fOut << "\n\tthis->ProcessEvent(Func, &Parms);\n";
                            }

                            const IRProperty* retPrm = nullptr;
                            for (const auto& prm : fn.Params) {
                                if (prm.IsReturnParam) {
                                    retPrm = &prm;
                                    continue;
                                }
                                if (prm.IsOutParam && !prm.IsConstParam) {
                                    fOut << "\tif (" << prm.CppName << " != nullptr)\n";
                                    fOut << "\t\t*" << prm.CppName << " = Parms." << prm.CppName << ";\n";
                                }
                            }
                            if (retPrm) {
                                fOut << "\n\treturn Parms.ReturnValue;\n";
                            }
                            fOut << "}\n\n";
                        }
                    }
                    fOut << "} // namespace SDK\n";
                }
            }
        }

        void EmitSupportHeaders(const std::string& sdkRoot, const std::string& sdkSub) {
            (void)sdkRoot;

            {
                std::ofstream out(sdkSub + "\\Offsets.hpp", std::ios::out | std::ios::trunc);
                out << "#pragma once\n\n#include <cstdint>\n\n";
                out << "namespace SDK::Offsets\n{\n";
                out << "\tinline constexpr int32_t ProcessEventIdx = " << Offsets::ProcessEventIdx << ";\n";
                out << "\tinline constexpr uintptr_t ProcessEvent  = 0x" << ToHex(Offsets::ProcessEventAddress) << ";\n";
                out << "\tinline constexpr uintptr_t GObjects      = 0x" << ToHex(Offsets::GUObjectArray + Offsets::FUObjectArrayToTUObjectArray) << ";\n";
                out << "\tinline constexpr uintptr_t GNames        = 0x" << ToHex(Offsets::GNames + Offsets::GNamesToFNamePool) << ";\n";
                out << "\tinline constexpr uintptr_t GWorld        = 0x" << ToHex(Offsets::GWorld) << ";\n\n";
                out << "\tinline constexpr uint32_t FUObjectItemSize = 0x" << ToHex(Offsets::FUObjectItemSize) << ";\n";
                out << "\tinline constexpr uint32_t FUObjectItemPadd = 0x" << ToHex(Offsets::FUObjectItemPadd) << ";\n";
                out << "\tinline constexpr uint32_t TUObjectNumElements = 0x" << ToHex(Offsets::TUObjectArrayToNumElements) << ";\n";
                out << "\tinline constexpr uint32_t TUObjectChunkSize   = 0x" << ToHex(Offsets::TUObjectArrayChunkSize) << ";\n";
                out << "\tinline constexpr uint32_t FNameSize        = 0x" << ToHex(Offsets::FNameSize) << ";\n";
                out << "\tinline constexpr uint32_t FNameStride      = 0x" << ToHex(Offsets::FNameStride) << ";\n";
                out << "\tinline constexpr uint32_t FNameEntryHeader = 0x" << ToHex(Offsets::FNameEntryHeader) << ";\n";
                out << "\tinline constexpr uint32_t FNameEntryStr    = 0x" << ToHex(Offsets::FNameEntryToString) << ";\n";
                out << "\tinline constexpr uint32_t FNameEntryLenBit = 0x" << ToHex(Offsets::FNameEntryToLenBit) << ";\n";
                out << "\tinline constexpr uint32_t UFieldNext       = 0x" << ToHex(Offsets::UFieldToNext) << ";\n";
                out << "\tinline constexpr uint32_t UStructSuper     = 0x" << ToHex(Offsets::UStructToSuperStruct) << ";\n";
                out << "\tinline constexpr uint32_t UStructChildren  = 0x" << ToHex(Offsets::UStructToChildren) << ";\n";
                out << "}\n";
            }

            {
                std::ofstream out(sdkSub + "\\UnrealContainers.hpp", std::ios::out | std::ios::trunc);
                out << R"(#pragma once

#include <cstdint>
#include <string>
#include <cstring>

namespace SDK
{
using int8   = int8_t;
using int16  = int16_t;
using int32  = int32_t;
using int64  = int64_t;
using uint8  = uint8_t;
using uint16 = uint16_t;
using uint32 = uint32_t;
using uint64 = uint64_t;

class UObject;
class UClass;

#pragma pack(push, 0x1)
template<typename T>
class TArray
{
public:
	T* Data;
	int32 NumElements;
	int32 MaxElements;

public:
	int32 Num() const { return NumElements; }
	bool IsValidIndex(int32 Index) const { return Index >= 0 && Index < NumElements; }
	T& operator[](int32 Index) { return Data[Index]; }
	const T& operator[](int32 Index) const { return Data[Index]; }
	T* begin() { return Data; }
	T* end() { return Data ? Data + NumElements : nullptr; }
	const T* begin() const { return Data; }
	const T* end() const { return Data ? Data + NumElements : nullptr; }
};

class FString : public TArray<wchar_t>
{
public:
	std::string ToString() const
	{
		if (!Data || NumElements <= 0) return "";
		std::string out;
		out.reserve(static_cast<size_t>(NumElements));
		for (int32 i = 0; i < NumElements; ++i) {
			if (Data[i] == L'\0') break;
			out.push_back(Data[i] < 128 ? static_cast<char>(Data[i]) : '?');
		}
		return out;
	}
};

template<typename ElementType>
class TSet
{
public:
	uint8 Data[0x50];
};

template<typename KeyType, typename ValueType>
class TMap
{
public:
	uint8 Data[0x50];
};
#pragma pack(pop)

class TUObjectArray
{
public:
	int32 Num() const;
	UObject* GetByIndex(int32 Index) const;
	UObject* FindObject(const std::string& FullName) const;
	UClass* FindClassFast(const std::string& ClassName) const;
	UObject* FindDefaultObject(UClass* Clss) const;
};

} // namespace SDK
)";
            }

            {
                std::ofstream out(sdkSub + "\\PropertyFixup.hpp", std::ios::out | std::ios::trunc);
                out << "#pragma once\n\n#include \"UnrealContainers.hpp\"\n\n";
                out << "namespace SDK\n{\n\n#pragma pack(push, 0x1)\n";
                out << "class FName\n{\npublic:\n\tuint32 ComparisonIndex;\n\tuint32 Number;\n";
                if (Offsets::FNameSize > 8) {
                    out << "\tuint8 Extra[" << (Offsets::FNameSize - 8) << "];\n";
                }
                out << "\n\tstd::string ToString() const;\n"
                    << "\tbool operator==(const FName& Other) const { return ComparisonIndex == Other.ComparisonIndex; }\n"
                    << "\tbool operator!=(const FName& Other) const { return !(*this == Other); }\n"
                    << "};\n"
                    << "static_assert(sizeof(FName) == 0x" << ToHex(Offsets::FNameSize) << ", \"Wrong FName size\");\n\n";

                out << "class FText\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.FTextSize) << "];\n};\n\n";
                out << "struct FWeakObjectPtr\n{\npublic:\n\tint32 ObjectIndex;\n\tint32 ObjectSerialNumber;\n};\n\n";
                out << "template<typename T>\nclass TWeakObjectPtr : public FWeakObjectPtr\n{\npublic:\n\tT* Get() const;\n};\n\n";
                out << "template<typename T>\nclass TLazyObjectPtr\n{\npublic:\n\tuint8 Pad[0x1C];\n};\n\n";
                out << "template<typename T>\nclass TSoftObjectPtr\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.SoftObjectPtrSize) << "];\n};\n\n";
                out << "template<typename T>\nclass TSoftClassPtr\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.SoftObjectPtrSize) << "];\n};\n\n";
                out << "template<typename T>\nclass TSubclassOf\n{\npublic:\n\tclass UClass* ClassPtr;\n\toperator UClass*() const { return ClassPtr; }\n};\n\n";
                out << "struct FScriptInterface\n{\npublic:\n\tclass UObject* ObjectPointer;\n\tvoid* InterfacePointer;\n};\n\n";
                out << "template<typename InterfaceType>\nclass TScriptInterface : public FScriptInterface {};\n\n";
                out << "struct FScriptDelegate\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.DelegateSize) << "];\n};\n\n";
                out << "struct FMulticastInlineDelegate\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.MulticastInlineDelegateSize) << "];\n};\n\n";
                out << "struct FMulticastSparseDelegate\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.MulticastSparseDelegateSize) << "];\n};\n\n";
                out << "struct FFieldPath\n{\npublic:\n\tuint8 Pad[0x" << ToHex(Sizes.FieldPathSize) << "];\n};\n\n";
                out << "#pragma pack(pop)\n\n} // namespace SDK\n";
            }

            {
                std::ofstream out(sdkSub + "\\Basic.hpp", std::ios::out | std::ios::trunc);
                out << R"(#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <cstdint>
#include <cstddef>
#include <string>

#include "Offsets.hpp"
#include "UnrealContainers.hpp"
#include "PropertyFixup.hpp"

namespace SDK
{
	class UObject;
	class UClass;
	class UFunction;

	namespace InSDKUtils
	{
		inline uintptr_t GetImageBase()
		{
			return reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
		}

		template<typename FuncType>
		inline FuncType GetVirtualFunction(const void* Instance, int32 Index)
		{
			auto VTable = *reinterpret_cast<void* const* const*>(Instance);
			return reinterpret_cast<FuncType>(VTable[Index]);
		}
	}

	inline TUObjectArray* GObjects = nullptr;
	void InitGObjects();
}
)";
            }

            {
                std::ofstream out(sdkSub + "\\Basic.cpp", std::ios::out | std::ios::trunc);
                out << R"(#include "Basic.hpp"
#include "CoreUObject_classes.hpp"

namespace SDK
{

void InitGObjects()
{
	GObjects = reinterpret_cast<TUObjectArray*>(InSDKUtils::GetImageBase() + Offsets::GObjects);
}

int32 TUObjectArray::Num() const
{
	return *reinterpret_cast<const int32*>(reinterpret_cast<uintptr_t>(this) + Offsets::TUObjectNumElements);
}

UObject* TUObjectArray::GetByIndex(int32 Index) const
{
	if (Index < 0 || Index >= Num()) return nullptr;
	uintptr_t* Chunks = *reinterpret_cast<uintptr_t* const*>(this);
	if (!Chunks) return nullptr;
	uint32 ChunkIdx = static_cast<uint32>(Index) / Offsets::TUObjectChunkSize;
	uint32 ElemIdx  = static_cast<uint32>(Index) % Offsets::TUObjectChunkSize;
	uintptr_t Chunk = Chunks[ChunkIdx];
	if (!Chunk) return nullptr;
	return *reinterpret_cast<UObject* const*>(Chunk + Offsets::FUObjectItemPadd + ElemIdx * Offsets::FUObjectItemSize);
}

UObject* TUObjectArray::FindObject(const std::string& FullName) const
{
	int32 Count = Num();
	for (int32 i = 0; i < Count; ++i) {
		UObject* Obj = GetByIndex(i);
		if (Obj && Obj->GetFullName() == FullName) {
			return Obj;
		}
	}
	return nullptr;
}

UClass* TUObjectArray::FindClassFast(const std::string& ClassName) const
{
	int32 Count = Num();
	for (int32 i = 0; i < Count; ++i) {
		UObject* Obj = GetByIndex(i);
		if (Obj && Obj->GetName() == ClassName && Obj->Class && Obj->Class->GetName() == "Class") {
			return reinterpret_cast<UClass*>(Obj);
		}
	}
	return nullptr;
}

UObject* TUObjectArray::FindDefaultObject(UClass* Clss) const
{
	if (!Clss) return nullptr;
	std::string Target = "Default__" + Clss->GetName();
	int32 Count = Num();
	for (int32 i = 0; i < Count; ++i) {
		UObject* Obj = GetByIndex(i);
		if (Obj && Obj->GetName() == Target && Obj->Class == Clss) {
			return Obj;
		}
	}
	return nullptr;
}

std::string FName::ToString() const
{
	uintptr_t Pool = InSDKUtils::GetImageBase() + Offsets::GNames;
	uint32 Block = ComparisonIndex >> 16;
	uint16 Offset = static_cast<uint16>(ComparisonIndex & 0xFFFF);
	uintptr_t* Blocks = reinterpret_cast<uintptr_t*>(Pool + 0x10);
	uintptr_t Entry = Blocks[Block] + Offsets::FNameStride * Offset;
	uint16 Header = *reinterpret_cast<const uint16*>(Entry + Offsets::FNameEntryHeader);
	int32 Len = Header >> Offsets::FNameEntryLenBit;
	if (Len <= 0 || Len >= 250) return "None";
	const char* Str = reinterpret_cast<const char*>(Entry + Offsets::FNameEntryStr);
	return std::string(Str, static_cast<size_t>(Len));
}

class UClass* UObject::StaticClass()
{
	static class UClass* Clss = nullptr;
	if (!Clss) Clss = FindClassFast("Object");
	return Clss;
}

class UObject* UObject::GetDefaultObj()
{
	if (!GObjects) InitGObjects();
	return GObjects ? GObjects->FindDefaultObject(StaticClass()) : nullptr;
}

void UObject::ProcessEvent(class UFunction* Function, void* Parms) const
{
	using ProcessEventFn = void(__thiscall*)(const UObject*, UFunction*, void*);
	if (Offsets::ProcessEventIdx >= 0) {
		InSDKUtils::GetVirtualFunction<ProcessEventFn>(this, Offsets::ProcessEventIdx)(this, Function, Parms);
	} else if (Offsets::ProcessEvent != 0) {
		reinterpret_cast<ProcessEventFn>(InSDKUtils::GetImageBase() + Offsets::ProcessEvent)(this, Function, Parms);
	}
}

bool UObject::IsA(class UClass* CmpClass) const
{
	uintptr_t Cur = reinterpret_cast<uintptr_t>(this->Class);
	uintptr_t Target = reinterpret_cast<uintptr_t>(CmpClass);
	while (Cur) {
		if (Cur == Target) return true;
		Cur = *reinterpret_cast<const uintptr_t*>(Cur + Offsets::UStructSuper);
	}
	return false;
}

class UObject* UObject::FindObjectImpl(const std::string& FullName)
{
	if (!GObjects) InitGObjects();
	return GObjects ? GObjects->FindObject(FullName) : nullptr;
}

class UObject* UObject::FindDefaultObjectImpl(class UClass* Clss)
{
	if (!GObjects) InitGObjects();
	return GObjects ? GObjects->FindDefaultObject(Clss) : nullptr;
}

class UClass* UObject::FindClassFast(const std::string& ClassName)
{
	if (!GObjects) InitGObjects();
	return GObjects ? GObjects->FindClassFast(ClassName) : nullptr;
}

std::string UObject::GetName() const
{
	return Name.ToString();
}

std::string UObject::GetFullName() const
{
	std::string Temp;
	for (UObject* Out = Outer; Out; Out = Out->Outer) {
		Temp = Out->GetName() + "." + Temp;
	}
	std::string ClsName = Class ? Class->GetName() : "None";
	return ClsName + " " + Temp + GetName();
}

class UFunction* UClass::GetFunction(const std::string& ClassName, const std::string& FuncName) const
{
	(void)ClassName;
	uintptr_t CurStruct = reinterpret_cast<uintptr_t>(this);
	while (CurStruct) {
		uintptr_t Child = *reinterpret_cast<const uintptr_t*>(CurStruct + Offsets::UStructChildren);
		while (Child) {
			UObject* Obj = reinterpret_cast<UObject*>(Child);
			if (Obj->GetName() == FuncName) {
				return reinterpret_cast<UFunction*>(Obj);
			}
			Child = *reinterpret_cast<const uintptr_t*>(Child + Offsets::UFieldNext);
		}
		CurStruct = *reinterpret_cast<const uintptr_t*>(CurStruct + Offsets::UStructSuper);
	}
	return nullptr;
}

} // namespace SDK
)";
            }
        }

        void EmitMasterHeader(const std::string& sdkRoot) {
            std::ofstream out(sdkRoot + "\\SDK.hpp", std::ios::out | std::ios::trunc);
            out << "#pragma once\n\n";
            out << "// Generated by UE4-Dumper\n\n";
            out << "#include \"SDK/Basic.hpp\"\n\n";
            for (uintptr_t pkgAddr : SortedPackageOrder) {
                const auto& pkg = Packages[pkgAddr];
                out << "#include \"SDK/" << pkg.CleanName << "_structs.hpp\"\n";
                out << "#include \"SDK/" << pkg.CleanName << "_classes.hpp\"\n";
            }
        }
    };

}
