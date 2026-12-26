#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Templates/Types/TMemberTypes.h"
#include "Core/Templates/Types/TypeHash.h"

#include <type_traits>
#include <utility>

// Whether a type is a TStaticArray
template <typename Type>
struct TIsBinaryFixedArray
{
    static constexpr bool bValue = false;
};

template <typename ElementType, int32 Count, typename IndicesType>
struct TIsBinaryFixedArray<TStaticArray<ElementType, Count, IndicesType>>
{
    static constexpr bool bValue = true;
};

// Writes and reads values as bytes, struct by member, failing safely on cut-short data
class LBinaryLibrary final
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

        /** Moves past the next Count bytes and views them in OutBytes */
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
                LMemoryLibrary::Copy(To, Taken.GetData(), static_cast<size_t>(Count));
            }
            return true;
        }
    };

public: // Functions
    LBinaryLibrary() = delete;

    /** Adds Value to Bytes: numbers as in memory, else member by member */
    template <typename Type>
    static void Write(TArray<uint8>& Bytes, const Type& Value);

    /** Reads Value as Write wrote it; false when the bytes end first or a length cannot be right */
    template <typename Type>
    [[nodiscard]] static bool Read(FReader& Reader, Type& Value);

    /** The hash of Type's layout: its size and its members' types in order, through every type it holds */
    template <typename Type>
    [[nodiscard]] static consteval uint64 HashLayout();

private: // Functions
    /** Reads a list as Write wrote it, its count first; false when the count cannot be right */
    template <typename Type>
    [[nodiscard]] static bool ReadList(FReader& Reader, Type& List);

    /** True when Type is numbers only, so its bytes can be copied as they are */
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

    /** The layout hash of a struct of Size bytes with the members MemberTypes */
    template <typename... MemberTypes>
    [[nodiscard]] static consteval uint64 HashMembers(uint64 Size, TTypeList<MemberTypes...>)
    {
        uint64 Hash = HashCombine(HashName("struct"), Size);
        ((Hash = HashCombine(Hash, HashLayout<MemberTypes>())), ...);
        return Hash;
    }

    /** True when the members MemberTypes are numbers only and fill Size bytes without gaps */
    template <typename... MemberTypes>
    [[nodiscard]] static consteval bool AreBlocks(size_t Size, TTypeList<MemberTypes...>)
    {
        return (IsBlock<MemberTypes>() && ...) && (sizeof(MemberTypes) + ... + 0) == Size;
    }
};

template <typename Type>
void LBinaryLibrary::Write(TArray<uint8>& Bytes, const Type& Value)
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
        static_assert(std::is_class_v<Type> && !std::is_union_v<Type>, "Binary data holds numbers, enums, strings, lists, fixed arrays and structs");
        const auto& [... Members] = Value;
        (Write(Bytes, Members), ...);
    }
}

template <typename Type>
bool LBinaryLibrary::Read(FReader& Reader, Type& Value)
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
        auto& [... Members] = Value;
        return (Read(Reader, Members) && ...);
    }
}

template <typename Type>
consteval uint64 LBinaryLibrary::HashLayout()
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
        return HashCombine(HashName("enum"), HashLayout<std::underlying_type_t<Type>>());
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
        static_assert(std::is_class_v<Type> && !std::is_union_v<Type>, "Binary data holds numbers, enums, strings, lists, fixed arrays and structs");
        return HashMembers(sizeof(Type), TMemberTypes<Type>());
    }
}

template <typename Type>
bool LBinaryLibrary::ReadList(FReader& Reader, Type& List)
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
consteval bool LBinaryLibrary::IsBlock()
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
        return AreBlocks(sizeof(Type), TMemberTypes<Type>());
    }
    else
    {
        return false;
    }
}

template <typename Type>
consteval bool LBinaryLibrary::IsList()
{
    return TListOf<Type>::bList;
}

template <typename Type>
consteval bool LBinaryLibrary::IsFixedArray()
{
    if constexpr (std::is_array_v<Type>)
    {
        return true;
    }
    else
    {
        return TIsBinaryFixedArray<Type>::bValue;
    }
}

consteval uint64 LBinaryLibrary::HashName(const char* Text)
{
    // 64-bit FNV-1a
    uint64 Hash = 0xCBF29CE484222325ull;
    for (; *Text != '\0'; ++Text)
    {
        Hash = (Hash ^ static_cast<uint8>(*Text)) * 0x100000001B3ull;
    }
    return Hash;
}
