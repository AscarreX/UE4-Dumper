#pragma once

#include "Structures.h"

inline bool isStartWith(const std::string& str, const char* check) {
    return (str.rfind(check, 0) == 0);
}

inline bool isEqual(const std::string& s1, const char* check) {
    return (s1 == check);
}

inline bool isScanned(uintptr_t structPtr) {
    return scannedStructPtrs.count(structPtr) > 0;
}

inline void ResetScannedStructs() {
    scannedStructPtrs.clear();
}

inline bool isContain(const std::string& str, const std::string& check) {
    return (str.find(check) != std::string::npos);
}

inline std::string ResolveProperty(std::list<uintptr_t>& recurrce, uintptr_t prop, int depth = 0) {
    if (!IsCanonicalUserAddress(prop) || depth > 8) return "NULL";

    std::string ClassName = Offsets::useFField ? FField::getClassName(prop) : UObject::getClassName(prop);
    std::string PropertyName = Offsets::useFField
        ? FField::getName(prop) + "(" + ClassName + ")"
        : UObject::getName(prop) + "(" + ClassName + ")";

    static const std::unordered_map<std::string,
        std::function<std::string(uintptr_t, std::list<uintptr_t>&, int)>> handlers = {

        {"ObjectProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t cls = UObjectProperty::getPropertyClass(p);
            if (IsCanonicalUserAddress(cls)) r.push_back(cls);
            return UObject::getName(cls) + "*";
        }},
        {"ObjectPtrProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t cls = UObjectProperty::getPropertyClass(p);
            if (IsCanonicalUserAddress(cls)) r.push_back(cls);
            return UObject::getName(cls) + "*";
        }},
        {"WeakObjectProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t cls = UObjectProperty::getPropertyClass(p);
            if (IsCanonicalUserAddress(cls)) r.push_back(cls);
            return UObject::getName(cls) + "*";
        }},
        {"LazyObjectProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t cls = UObjectProperty::getPropertyClass(p);
            if (IsCanonicalUserAddress(cls)) r.push_back(cls);
            return UObject::getName(cls) + "*";
        }},
        {"AssetObjectProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t cls = UObjectProperty::getPropertyClass(p);
            if (IsCanonicalUserAddress(cls)) r.push_back(cls);
            return UObject::getName(cls) + "*";
        }},
        {"SoftObjectProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t cls = UObjectProperty::getPropertyClass(p);
            if (IsCanonicalUserAddress(cls)) r.push_back(cls);
            return UObject::getName(cls) + "*";
        }},

        {"ClassProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t meta = UClassProperty::getMetaClass(p);
            if (IsCanonicalUserAddress(meta)) r.push_back(meta);
            return "class " + UObject::getName(meta);
        }},
        {"ClassPtrProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t meta = UClassProperty::getMetaClass(p);
            if (IsCanonicalUserAddress(meta)) r.push_back(meta);
            return "class " + UObject::getName(meta);
        }},
        {"AssetClassProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t meta = UClassProperty::getMetaClass(p);
            if (IsCanonicalUserAddress(meta)) r.push_back(meta);
            return "class " + UObject::getName(meta);
        }},
        {"SoftClassProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t meta = UClassProperty::getMetaClass(p);
            if (IsCanonicalUserAddress(meta)) r.push_back(meta);
            return "class " + UObject::getName(meta);
        }},

        {"InterfaceProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t iface = UInterfaceProperty::getInterfaceClass(p);
            if (IsCanonicalUserAddress(iface)) r.push_back(iface);
            return "interface class " + UObject::getName(iface);
        }},

        {"StructProperty", [](uintptr_t p, std::list<uintptr_t>& r, int) {
            uintptr_t s = UStructProperty::getStruct(p);
            if (IsCanonicalUserAddress(s)) r.push_back(s);
            return UObject::getName(s);
        }},

        {"ArrayProperty", [](uintptr_t p, std::list<uintptr_t>& r, int d) {
            return ResolveProperty(r, UArrayProperty::getInner(p), d + 1) + "[]";
        }},

        {"SetProperty", [](uintptr_t p, std::list<uintptr_t>& r, int d) {
            return "<" + ResolveProperty(r, USetProperty::getElementProp(p), d + 1) + ">";
        }},

        {"MapProperty", [](uintptr_t p, std::list<uintptr_t>& r, int d) {
            return "<" + ResolveProperty(r, UMapProperty::getKeyProp(p), d + 1) + "," +
                ResolveProperty(r, UMapProperty::getValueProp(p), d + 1) + ">";
        }},

        {"BoolProperty", [](auto, auto&, int) { return "bool"; }},
        {"ByteProperty", [](auto, auto&, int) { return "byte"; }},
        {"IntProperty", [](auto, auto&, int) { return "int"; }},
        {"Int8Property", [](auto, auto&, int) { return "int8"; }},
        {"Int16Property", [](auto, auto&, int) { return "int16"; }},
        {"Int64Property", [](auto, auto&, int) { return "int64"; }},
        {"UInt16Property", [](auto, auto&, int) { return "uint16"; }},
        {"UInt32Property", [](auto, auto&, int) { return "UINT32"; }},
        {"UINT32Property", [](auto, auto&, int) { return "UINT32"; }},
        {"UInt64Property", [](auto, auto&, int) { return "UINT64"; }},
        {"UINT64Property", [](auto, auto&, int) { return "UINT64"; }},
        {"DoubleProperty", [](auto, auto&, int) { return "double"; }},
        {"FloatProperty", [](auto, auto&, int) { return "float"; }},
        {"EnumProperty", [](uintptr_t p, auto&, int) {
            uintptr_t enm = UEnumProperty::getEnum(p);
            return IsCanonicalUserAddress(enm) ? UObject::getName(enm) : "enum";
        }},
        {"StrProperty", [](auto, auto&, int) { return "FString"; }},
        {"TextProperty", [](auto, auto&, int) { return "FText"; }},
        {"NameProperty", [](auto, auto&, int) { return "FName"; }},
        {"DelegateProperty", [](auto, auto&, int) { return "delegate"; }},
        {"MulticastDelegateProperty", [](auto, auto&, int) { return "delegate"; }},
        {"MulticastInlineDelegateProperty", [](auto, auto&, int) { return "delegate"; }},
        {"MulticastSparseDelegateProperty", [](auto, auto&, int) { return "delegate"; }}
    };

    auto it = handlers.find(ClassName);
    if (it != handlers.end())
        return it->second(prop, recurrce, depth);

    return PropertyName;
}

inline void WriteSingleTxtProperty(std::ofstream& sdk, std::list<uintptr_t>& recurrce, uintptr_t prop, const std::string& oname, const std::string& cname) {
    if (isEqual(cname, "ObjectProperty") || isEqual(cname, "ObjectPtrProperty") ||
        isEqual(cname, "WeakObjectProperty") || isEqual(cname, "LazyObjectProperty") ||
        isEqual(cname, "AssetObjectProperty") || isEqual(cname, "SoftObjectProperty")) {
        uintptr_t propertyClass = UObjectProperty::getPropertyClass(prop);
        sdk << "\t" << UObject::getName(propertyClass) << "* " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
        if (IsCanonicalUserAddress(propertyClass)) recurrce.push_back(propertyClass);
    }
    else if (isEqual(cname, "ClassProperty") || isEqual(cname, "ClassPtrProperty") ||
        isEqual(cname, "AssetClassProperty") || isEqual(cname, "SoftClassProperty")) {
        uintptr_t metaClass = UClassProperty::getMetaClass(prop);
        sdk << "\tclass " << UObject::getName(metaClass) << "* " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
        if (IsCanonicalUserAddress(metaClass)) recurrce.push_back(metaClass);
    }
    else if (isEqual(cname, "InterfaceProperty")) {
        uintptr_t interfaceClass = UInterfaceProperty::getInterfaceClass(prop);
        sdk << "\tinterface class " << UObject::getName(interfaceClass) << "* " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
        if (IsCanonicalUserAddress(interfaceClass)) recurrce.push_back(interfaceClass);
    }
    else if (isEqual(cname, "StructProperty")) {
        uintptr_t Struct = UStructProperty::getStruct(prop);
        sdk << "\t" << UObject::getName(Struct) << " " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
        if (IsCanonicalUserAddress(Struct)) recurrce.push_back(Struct);
    }
    else if (isEqual(cname, "ArrayProperty")) {
        sdk << "\t" << ResolveProperty(recurrce, UArrayProperty::getInner(prop)) << "[] " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
    }
    else if (isEqual(cname, "SetProperty")) {
        sdk << "\t<" << ResolveProperty(recurrce, USetProperty::getElementProp(prop)) << "> " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
    }
    else if (isEqual(cname, "MapProperty")) {
        sdk << "\t<" << ResolveProperty(recurrce, UMapProperty::getKeyProp(prop)) << ","
            << ResolveProperty(recurrce, UMapProperty::getValueProp(prop)) << "> " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
    }
    else if (isEqual(cname, "BoolProperty")) {
        sdk << "\tbool " << oname << ";"
            << std::setbase(10) << "//(ByteOffset: " << static_cast<int>(UBoolProperty::getByteOffset(prop))
            << ", ByteMask: " << static_cast<int>(UBoolProperty::getByteMask(prop))
            << ", FieldMask: " << static_cast<int>(UBoolProperty::getFieldMask(prop)) << ")"
            << "[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
    }
    else if (isEqual(cname, "EnumProperty")) {
        uintptr_t enm = UEnumProperty::getEnum(prop);
        std::string enmName = IsCanonicalUserAddress(enm) ? UObject::getName(enm) : "enum";
        sdk << "\t" << enmName << " " << oname << ";"
            << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
            << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
    }
    else {
        static const std::unordered_map<std::string, const char*> simpleTypes = {
            {"ByteProperty", "byte"},
            {"IntProperty", "int"},
            {"Int8Property", "int8"},
            {"Int16Property", "int16"},
            {"Int64Property", "int64"},
            {"UInt16Property", "uint16"},
            {"UInt32Property", "UINT32"},
            {"UINT32Property", "UINT32"},
            {"UInt64Property", "UINT64"},
            {"UINT64Property", "UINT64"},
            {"DoubleProperty", "double"},
            {"FloatProperty", "float"},
            {"StrProperty", "FString"},
            {"TextProperty", "FText"},
            {"NameProperty", "FName"},
            {"DelegateProperty", "delegate"},
            {"MulticastDelegateProperty", "delegate"},
            {"MulticastInlineDelegateProperty", "delegate"},
            {"MulticastSparseDelegateProperty", "delegate"},
            {"XigPtrProperty", "XigPtrProperty"}
        };
        auto it = simpleTypes.find(cname);
        if (it != simpleTypes.end()) {
            sdk << "\t" << it->second << " " << oname << ";"
                << "//[Offset: 0x" << std::setbase(16) << UProperty::getOffset(prop) << ", "
                << "Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
        } else {
            sdk << "\t" << cname << " " << oname << ";"
                << "//[Size: 0x" << std::setbase(16) << UProperty::getElementSize(prop) << "]\n";
        }
    }
}

inline void WriteTxtFunction(std::ofstream& sdk, std::list<uintptr_t>& recurrce, uintptr_t prop, const std::string& oname, bool useFFieldForParams) {
    std::string returnVal = "void";
    std::string params;

    uintptr_t funcParam = useFFieldForParams ? UStruct::getChildProperties(prop) : UStruct::getChildren(prop);
    int guard = 0;
    while (IsCanonicalUserAddress(funcParam) && guard++ < 128) {
        UINT64 PropertyFlags = UProperty::getPropertyFlags(funcParam);

        if ((PropertyFlags & 0x0000000000000400ULL) == 0x0000000000000400ULL) {
            returnVal = ResolveProperty(recurrce, funcParam);
        } else {
            if ((PropertyFlags & 0x0000000000000100ULL) == 0x0000000000000100ULL) {
                params += "out ";
            }
            if (!useFFieldForParams && (PropertyFlags & 0x0000000008000000ULL) == 0x0000000008000000ULL) {
                params += "ref ";
            }
            if ((PropertyFlags & 0x0000000000000002ULL) == 0x0000000000000002ULL) {
                params += "const ";
            }
            params += ResolveProperty(recurrce, funcParam);
            params += " ";
            params += useFFieldForParams ? FField::getName(funcParam) : UObject::getName(funcParam);
            params += ", ";
        }

        funcParam = useFFieldForParams ? FField::getNext(funcParam) : UField::getNext(funcParam);
    }

    if (params.size() >= 2) {
        params.pop_back();
        params.pop_back();
    }

    sdk << "\t";
    INT32 FunctionFlags = UFunction::getFunctionFlags(prop);
    if ((FunctionFlags & 0x00002000) == 0x00002000) sdk << "static ";
    if (!useFFieldForParams) {
        if ((FunctionFlags & 0x00000001) == 0x00000001) sdk << "final ";
        if ((FunctionFlags & 0x00020000) == 0x00020000) sdk << "public ";
        if ((FunctionFlags & 0x00040000) == 0x00040000) sdk << "private ";
        if ((FunctionFlags & 0x00080000) == 0x00080000) sdk << "protected ";
    }

    uintptr_t fnPtr = UFunction::getFunc(prop);
    uintptr_t fnRva = (fnPtr >= Memory.ModuleBase) ? (fnPtr - Memory.ModuleBase) : 0;
    sdk << returnVal << " " << oname << "(" << params << ");"
        << "// 0x" << std::setbase(16) << fnRva << "\n";
}

inline std::list<uintptr_t> WriteChildStructures(std::ofstream& sdk, uintptr_t childprop) {
    std::list<uintptr_t> recurrce;
    uintptr_t child = childprop;
    int guard = 0;
    while (IsCanonicalUserAddress(child) && guard++ < 4096) {
        std::string oname = UObject::getName(child);
        std::string cname = UObject::getClassName(child);

        if (isStartWith(cname, "Function") || isEqual(cname, "DelegateFunction")) {
            WriteTxtFunction(sdk, recurrce, child, oname, false);
        } else {
            WriteSingleTxtProperty(sdk, recurrce, child, oname, cname);
        }
        child = UField::getNext(child);
    }
    return recurrce;
}

inline std::list<uintptr_t> WriteChildStructuresNew(std::ofstream& sdk, uintptr_t childprop) {
    std::list<uintptr_t> recurrce;
    uintptr_t child = childprop;
    int guard = 0;
    while (IsCanonicalUserAddress(child) && guard++ < 4096) {
        std::string oname = FField::getName(child);
        std::string cname = FField::getClassName(child);
        WriteSingleTxtProperty(sdk, recurrce, child, oname, cname);
        child = FField::getNext(child);
    }
    return recurrce;
}

inline std::list<uintptr_t> WriteChildStructuresNew_Func(std::ofstream& sdk, uintptr_t childprop) {
    std::list<uintptr_t> recurrce;
    uintptr_t child = childprop;
    int guard = 0;
    while (IsCanonicalUserAddress(child) && guard++ < 4096) {
        std::string oname = UObject::getName(child);
        std::string cname = UObject::getClassName(child);

        if (isStartWith(cname, "Function") || isEqual(cname, "DelegateFunction")) {
            WriteTxtFunction(sdk, recurrce, child, oname, true);
        } else {
            sdk << "\t" << cname << " " << oname << ";"
                << "//[Size: 0x" << std::setbase(16) << UProperty::getElementSize(child) << "]\n";
        }
        child = UField::getNext(child);
    }
    return recurrce;
}

inline void DumpStructures(std::ofstream& sdk, uintptr_t clazz) {
    std::list<uintptr_t> recurrce;

    uintptr_t currStruct = clazz;
    while (UObject::isValid(currStruct)) {
        std::string name = UObject::getName(currStruct);
        if (isEqual(name, "None") || isContain(name, "/Game/") || isContain(name, "_png") || name.empty()) {
            break;
        }

        if (!isScanned(currStruct)) {
            scannedStructPtrs.insert(currStruct);
            sdk << "Class: " << UStruct::getStructClassPath(currStruct) << "\n";

            if (Offsets::useFField) {
                recurrce.merge(WriteChildStructuresNew(sdk, UStruct::getChildProperties(currStruct)));
                recurrce.merge(WriteChildStructuresNew_Func(sdk, UStruct::getChildren(currStruct)));
            } else {
                recurrce.merge(WriteChildStructures(sdk, UStruct::getChildren(currStruct)));
            }
            sdk << "\n--------------------------------\n";
        }

        currStruct = UStruct::getSuperClass(currStruct);
    }

    for (uintptr_t dep : recurrce) {
        DumpStructures(sdk, dep);
    }
}
