#pragma once

#include "CoreTypes.h"
#include "Strings/FStringView.h"
#include "Strings/Library/FChar.h"

// A key: a name and the hash of its lowercase form. A constant's hash is made at compile
// time, and two names compare by their hashes, so "Mesh" equals "mesh". A name made from text
// read at runtime views that text, which must outlive it
//
//     static constexpr FName Sound = FName("Sound");
//     const bool bIsSound = FName::FromRuntime(TypeText) == Sound;
class FName final
{
public: // Functions
    /** An empty name */
    constexpr FName() = default;

    /** The name Text, a literal known at compile time */
    consteval FName(const char* InText)
        : FName(FStringView(InText))
    {
    }

    /** The name Text, read at runtime, such as from a file; the name views Text, so it is for lookups and comparisons while Text lives */
    [[nodiscard]] static constexpr FName FromRuntime(FStringView Text) { return FName(Text); }

    /** The name's text, as it was written */
    [[nodiscard]] constexpr FStringView GetText() const { return Text; }

    /** Whether the name has no text */
    [[nodiscard]] constexpr bool IsEmpty() const { return Text.IsEmpty(); }

    /** The hash of the lowercase text, which keys hashed containers */
    [[nodiscard]] constexpr uint64 GetTypeHash() const { return Hash; }

    /** Whether the two names have the same lowercase hash */
    [[nodiscard]] constexpr bool operator==(const FName& Other) const { return Hash == Other.Hash; }

private:
    /** The name Text, with its hash */
    explicit constexpr FName(FStringView InText)
        : Text(InText), Hash(HashLowercase(InText))
    {
    }

    /** The 64-bit FNV-1a hash of Text with its ASCII letters in lowercase */
    [[nodiscard]] static constexpr uint64 HashLowercase(FStringView Text)
    {
        uint64 Result = 0xCBF29CE484222325ull;
        for (int32 Index = 0; Index < Text.Len(); ++Index)
        {
            Result = (Result ^ static_cast<uint8>(FChar::ToLower(Text[Index]))) * 0x100000001B3ull;
        }
        return Result;
    }

private: // Variables
    /** The name as it was written, owned by the literal or by whoever read it */
    FStringView Text;

    /** The hash of the lowercase text; the empty text's hash by default */
    uint64 Hash = 0xCBF29CE484222325ull;
};
