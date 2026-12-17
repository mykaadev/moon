#pragma once

#include "CoreMinimal.h"
#include "Misc/Library/FMemory.h"
#include "Templates/TypeHash.h"

#include <meta>
#include <type_traits>

// Writes and reads values as bytes, member by member through reflection: numbers, enums, bools,
// strings, TArrays, C arrays, TStaticArrays and structs without bases, nested to any depth. Runs
// of plain numbers are copied as they are in memory. Reading checks every length and every bool
// and fails, instead of reading past the end, on bytes that are cut short; numbers and enums are
// taken as they are, so a file that must catch damage carries a hash of its bytes. HashLayout
// names the layout of a type, so a file can carry it and refuse data written for an older layout
//
//     TArray<uint8> Bytes;
//     FBinary::Write(Bytes, Data);
//     FBinary::FReader Reader = FBinary::FReader(Bytes);
//     FMeshData Copy;
//     const bool bRead = FBinary::Read(Reader, Copy) && Reader.GetLeft() == 0;
//     static constexpr uint64 Layout = FBinary::HashLayout<FMeshData>();
class FBinary final
{
public: // Types
    /** A place in some bytes that reads move forward */
    struct FReader final
    {
        /** The bytes read from */
        TArrayView<const uint8> Bytes;

        /** How many of them are read */
        int32 Offset = 0;

        /** How many are left to read */
        [[nodiscard]] int32 GetLeft() const { return Bytes.Num() - Offset; }

        /** The bytes left to read */
        [[nodiscard]] TArrayView<const uint8> GetRest() const
        {
            return TArrayView<const uint8>(Bytes.GetData() + Offset, GetLeft());
        }

        /** Moves past the next Count bytes and views them in OutBytes; false, reading nothing, when fewer are left */
        [[nodiscard]] bool TakeView(int32 Count, TArrayView<const uint8>& OutBytes)
        {
            if (Count < 0 || Count > GetLeft())
            {
                return false;
            }
            OutBytes = TArrayView<const uint8>(Bytes.GetData() + Offset, Count);
            Offset += Count;
            return true;
        }

        /** Copies the next Count bytes to To; false, reading nothing, when fewer are left */
        [[nodiscard]] bool Take(void* To, int32 Count)
        {
            TArrayView<const uint8> Taken;
            if (!TakeView(Count, Taken))
            {
                return false;
            }
            if (Count > 0)
            {
                FMemory::Copy(To, Taken.GetData(), static_cast<size_t>(Count));
            }
            return true;
        }
    };

public: // Functions
    FBinary() = delete;

    /** Adds Value to Bytes: plain numbers and runs of them as they are in memory, everything else member by member */
    template <typename Type>
    static void Write(TArray<uint8>& Bytes, const Type& Value);

    /** Reads Value as Write wrote it; false when the bytes end first or a length cannot be right */
    template <typename Type>
    [[nodiscard]] static bool Read(FReader& Reader, Type& Value);

    /** The hash of Type's layout: its members' names, types and places, through every type it holds */
    template <typename Type>
    [[nodiscard]] static consteval uint64 HashLayout();

private: // Functions
    /** Reads a list as Write wrote it, its count first; false when the count cannot be right */
    template <typename Type>
    [[nodiscard]] static bool ReadList(FReader& Reader, Type& List);

    /** True when Type is numbers only, with no gaps between them, so its bytes can be copied as they are */
    template <typename Type>
    [[nodiscard]] static consteval bool IsBlock();

    /** True when Type is a TArray */
    template <typename Type>
    [[nodiscard]] static consteval bool IsList();

    /** True when Type is a C array or a TStaticArray, a fixed number of elements stored inline */
    template <typename Type>
    [[nodiscard]] static consteval bool IsFixedArray();

    /** A hash of Text, a name, that works at compile time */
    [[nodiscard]] static consteval uint64 HashName(const char* Text);
};

template <typename Type>
void FBinary::Write(TArray<uint8>& Bytes, const Type& Value)
{
    if constexpr (std::is_same_v<Type, bool>)
    {
        Write(Bytes, static_cast<uint8>(Value ? 1 : 0));
    }
    else if constexpr (IsBlock<Type>())
    {
        Bytes.Append(reinterpret_cast<const uint8*>(&Value), static_cast<int32>(sizeof(Type)));
    }
    else if constexpr (std::is_same_v<Type, FString>)
    {
        Write(Bytes, Value.Len());
        Bytes.Append(reinterpret_cast<const uint8*>(Value.GetCStr()), Value.Len());
    }
    else if constexpr (IsList<Type>())
    {
        using ElementType = TRemoveCVRef<decltype(*Value.GetData())>;
        Write(Bytes, Value.Num());
        if constexpr (IsBlock<ElementType>())
        {
            const int32 Size = Value.Num() * static_cast<int32>(sizeof(ElementType));
            Bytes.Append(reinterpret_cast<const uint8*>(Value.GetData()), Size);
        }
        else
        {
            for (const ElementType& Element : Value)
            {
                Write(Bytes, Element);
            }
        }
    }
    else if constexpr (IsFixedArray<Type>())
    {
        for (const TRemoveCVRef<decltype(Value[0])>& Element : Value)
        {
            Write(Bytes, Element);
        }
    }
    else
    {
        static_assert(std::is_class_v<Type> && !std::is_union_v<Type>
                && std::meta::bases_of(^^Type, std::meta::access_context::unchecked()).empty(),
            "Binary data holds numbers, enums, strings, lists, fixed arrays and structs without bases");
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            Write(Bytes, Value.[:Member:]);
        }
    }
}

template <typename Type>
bool FBinary::Read(FReader& Reader, Type& Value)
{
    if constexpr (std::is_same_v<Type, bool>)
    {
        uint8 Byte = 0;
        if (!Read(Reader, Byte) || Byte > 1)
        {
            return false;
        }
        Value = Byte == 1;
        return true;
    }
    else if constexpr (IsBlock<Type>())
    {
        return Reader.Take(&Value, static_cast<int32>(sizeof(Type)));
    }
    else if constexpr (std::is_same_v<Type, FString>)
    {
        int32 Length = 0;
        TArrayView<const uint8> Text;
        if (!Read(Reader, Length) || !Reader.TakeView(Length, Text))
        {
            return false;
        }
        Value = FString(reinterpret_cast<const char*>(Text.GetData()), Length);
        return true;
    }
    else if constexpr (IsList<Type>())
    {
        return ReadList(Reader, Value);
    }
    else if constexpr (IsFixedArray<Type>())
    {
        for (TRemoveCVRef<decltype(Value[0])>& Element : Value)
        {
            if (!Read(Reader, Element))
            {
                return false;
            }
        }
        return true;
    }
    else
    {
        bool bRead = true;
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            bRead = bRead && Read(Reader, Value.[:Member:]);
        }
        return bRead;
    }
}

template <typename Type>
consteval uint64 FBinary::HashLayout()
{
    if constexpr (std::is_same_v<Type, FString>)
    {
        return HashName("FString");
    }
    else if constexpr (IsList<Type>())
    {
        using ElementType = TRemoveCVRef<decltype(*std::declval<const Type&>().GetData())>;
        return HashCombine(HashName("TArray"), HashLayout<ElementType>());
    }
    else if constexpr (std::is_enum_v<Type>)
    {
        uint64 Hash = HashCombine(HashName("enum"), sizeof(Type));
        template for (constexpr std::meta::info Enumerator :
            std::define_static_array(std::meta::enumerators_of(^^Type)))
        {
            Hash = HashCombine(Hash, HashName(std::define_static_string(std::meta::identifier_of(Enumerator))));
            Hash = HashCombine(Hash, static_cast<uint64>([:Enumerator:]));
        }
        return Hash;
    }
    else if constexpr (std::is_arithmetic_v<Type>)
    {
        return HashCombine(sizeof(Type),
            (std::is_floating_point_v<Type> ? 2u : 0u) + (std::is_signed_v<Type> ? 1u : 0u)
                + (std::is_same_v<Type, bool> ? 4u : 0u));
    }
    else if constexpr (std::is_array_v<Type>)
    {
        return HashCombine(std::extent_v<Type>, HashLayout<std::remove_extent_t<Type>>());
    }
    else if constexpr (IsFixedArray<Type>())
    {
        using ElementType = TRemoveCVRef<decltype(*std::declval<const Type&>().GetData())>;
        return HashCombine(HashName("TStaticArray"), HashCombine(static_cast<uint64>(Type::Num()), HashLayout<ElementType>()));
    }
    else
    {
        static_assert(std::is_class_v<Type> && !std::is_union_v<Type> && std::meta::has_identifier(^^Type),
            "Binary data holds numbers, enums, strings, lists, fixed arrays and named structs");
        uint64 Hash = HashCombine(HashName(std::define_static_string(std::meta::identifier_of(^^Type))), sizeof(Type));
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            using MemberType = typename[:std::meta::type_of(Member):];
            Hash = HashCombine(Hash, HashName(std::define_static_string(std::meta::identifier_of(Member))));
            Hash = HashCombine(Hash, static_cast<uint64>(std::meta::offset_of(Member).bytes));
            Hash = HashCombine(Hash, HashLayout<MemberType>());
        }
        return Hash;
    }
}

template <typename Type>
bool FBinary::ReadList(FReader& Reader, Type& List)
{
    using ElementType = TRemoveCVRef<decltype(*List.GetData())>;
    int32 Count = 0;
    if (!Read(Reader, Count) || Count < 0)
    {
        return false;
    }
    if constexpr (IsBlock<ElementType>())
    {
        // The whole run must be left before anything is made for it
        const int64 Size = static_cast<int64>(Count) * static_cast<int64>(sizeof(ElementType));
        if (Size > Reader.GetLeft())
        {
            return false;
        }
        List.SetNum(Count);
        return Reader.Take(List.GetData(), static_cast<int32>(Size));
    }
    else
    {
        // Every element takes at least one byte, so a count above what is left is damage
        if (Count > Reader.GetLeft())
        {
            return false;
        }
        List.SetNum(Count);
        for (ElementType& Element : List)
        {
            if (!Read(Reader, Element))
            {
                return false;
            }
        }
        return true;
    }
}

template <typename Type>
consteval bool FBinary::IsBlock()
{
    if constexpr (std::is_same_v<Type, bool>)
    {
        return false;
    }
    else if constexpr (std::is_arithmetic_v<Type> || std::is_enum_v<Type>)
    {
        return true;
    }
    else if constexpr (std::is_array_v<Type>)
    {
        return IsBlock<std::remove_extent_t<Type>>();
    }
    else if constexpr (IsFixedArray<Type>())
    {
        using ElementType = TRemoveCVRef<decltype(*std::declval<const Type&>().GetData())>;
        return IsBlock<ElementType>() && sizeof(Type) == sizeof(ElementType) * static_cast<size_t>(Type::Num());
    }
    else if constexpr (std::is_class_v<Type> && std::is_trivially_copyable_v<Type>)
    {
        if (!std::meta::bases_of(^^Type, std::meta::access_context::unchecked()).empty())
        {
            return false;
        }
        bool bNumbers = true;
        size_t Size = 0;
        template for (constexpr std::meta::info Member : std::define_static_array(
                          std::meta::nonstatic_data_members_of(^^Type, std::meta::access_context::unchecked())))
        {
            using MemberType = typename[:std::meta::type_of(Member):];
            bNumbers = bNumbers && IsBlock<MemberType>();
            Size += sizeof(MemberType);
        }
        return bNumbers && Size == sizeof(Type);
    }
    else
    {
        return false;
    }
}

template <typename Type>
consteval bool FBinary::IsList()
{
    return std::meta::has_template_arguments(std::meta::dealias(^^Type))
        && std::meta::template_of(std::meta::dealias(^^Type)) == ^^TArray;
}

template <typename Type>
consteval bool FBinary::IsFixedArray()
{
    if constexpr (std::is_array_v<Type>)
    {
        return true;
    }
    else
    {
        return std::meta::has_template_arguments(std::meta::dealias(^^Type))
            && std::meta::template_of(std::meta::dealias(^^Type)) == ^^TStaticArray;
    }
}

consteval uint64 FBinary::HashName(const char* Text)
{
    // 64-bit FNV-1a
    uint64 Hash = 0xCBF29CE484222325ull;
    for (; *Text != '\0'; ++Text)
    {
        Hash = (Hash ^ static_cast<uint8>(*Text)) * 0x100000001B3ull;
    }
    return Hash;
}
