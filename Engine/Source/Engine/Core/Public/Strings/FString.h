#pragma once

#include "Containers/TArray.h"
#include "Containers/TArrayView.h"
#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"
#include "Strings/FStringView.h"
#include "Strings/TFormatString.h"
#include "Templates/TOptional.h"
#include "Templates/Utility.h"

#include <compare>
#include <cstdint>
#include <format>
#include <string>

// An owned, growable UTF-8 string. Lengths and indices count bytes
//
//     FString Greeting = "Hello";
//     Greeting += ", ";
//     Greeting += PlayerName;
//     FString Line = FString::Format("{} has {} points", PlayerName, Score);
class FString final
{
public: // Functions
    /** Constructor */
    FString() = default;

    /** Constructor */
    FString(const char* Text)
        : Data(Text != nullptr ? Text : "")
    {
    }

    /** Constructor */
    FString(const char* Text, int32 Length)
        : Data(Text, static_cast<std::size_t>(Length))
    {
    }

    /** Constructor */
    explicit FString(FStringView View)
        : Data(View.ToStdView())
    {
    }

    /** Constructor */
    explicit FString(std::string InData)
        : Data(MoveTemp(InData))
    {
    }

    /**
     * Builds a string from a format string and its arguments
     *
     *     FString::Format("Position: {}, {}", X, Y)
     */
    template <typename... ArgTypes>
    [[nodiscard]] static FString Format(TFormatString<ArgTypes...> FormatText, ArgTypes&&... Arguments)
    {
        return FString(std::format(FormatText, Forward<ArgTypes>(Arguments)...));
    }

    /** Joins Parts with Separator between each pair */
    [[nodiscard]] static FString Join(TArrayView<const FString> Parts, FStringView Separator);

    /**
     * Count with its digits grouped by threes, and the word that fits it
     *
     *     FString::FormatCount(12480, "triangle", "triangles") == "12,480 triangles"
     *     FString::FormatCount(1, "draw", "draws") == "1 draw"
     */
    [[nodiscard]] static FString FormatCount(int64 Count, FStringView Singular, FStringView Plural);

    /** Count with its digits grouped by threes, such as "-12,480" */
    [[nodiscard]] static FString GroupDigits(int64 Count);

    /** Length in bytes */
    [[nodiscard]] int32 Len() const { return static_cast<int32>(Data.size()); }

    /** True when the string has no bytes */
    [[nodiscard]] bool IsEmpty() const { return Data.empty(); }

    /** Removes all text */
    void Clear() { Data.clear(); }

    /** Makes room for Count bytes without changing the text */
    void Reserve(int32 Count) { Data.reserve(static_cast<std::size_t>(Count)); }

    /** The text as a null-terminated C string, valid until the string changes */
    [[nodiscard]] const char* GetCStr() const { return Data.c_str(); }

    /** The byte at Index. Checks that Index is in range */
    [[nodiscard]] char operator[](int32 Index) const
    {
        ENGINE_CHECKF(Index >= 0 && Index < Len(), "String index {} is out of range (length {}).", Index, Len());
        return Data[static_cast<std::size_t>(Index)];
    }

    /** The byte at Index. Checks that Index is in range */
    [[nodiscard]] char& operator[](int32 Index)
    {
        ENGINE_CHECKF(Index >= 0 && Index < Len(), "String index {} is out of range (length {}).", Index, Len());
        return Data[static_cast<std::size_t>(Index)];
    }

    /** A view of the whole string */
    [[nodiscard]] FStringView View() const { return FStringView(std::string_view(Data)); }

    /** A view of the whole string */
    operator FStringView() const { return View(); }

    /** Adds Text at the end */
    FString& Append(FStringView Text)
    {
        Data.append(Text.ToStdView());
        return *this;
    }

    /** Adds Character at the end */
    FString& AppendChar(char Character)
    {
        Data.push_back(Character);
        return *this;
    }

    /** Adds Text at the end */
    FString& operator+=(FStringView Text) { return Append(Text); }

    /** Adds Text at the end */
    FString& operator+=(const char* Text) { return Append(FStringView(Text)); }

    /** Adds Text at the end */
    FString& operator+=(const FString& Text) { return Append(Text.View()); }

    /** Adds Character at the end */
    FString& operator+=(char Character) { return AppendChar(Character); }

    /** True when both texts are the same */
    [[nodiscard]] bool Equals(FStringView Other, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return View().Equals(Other, Case);
    }

    /** True when the text begins with Prefix */
    [[nodiscard]] bool StartsWith(FStringView Prefix, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return View().StartsWith(Prefix, Case);
    }

    /** True when the text ends with Suffix */
    [[nodiscard]] bool EndsWith(FStringView Suffix, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return View().EndsWith(Suffix, Case);
    }

    /** True when Text occurs anywhere in the text */
    [[nodiscard]] bool Contains(FStringView Text, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return View().Contains(Text, Case);
    }

    /** Index of the first occurrence of Text at or after StartIndex, or IndexNone */
    [[nodiscard]] int32 Find(FStringView Text, ECaseSensitivity Case = ECaseSensitivity::Sensitive, int32 StartIndex = 0) const
    {
        return View().Find(Text, Case, StartIndex);
    }

    /** Index of the last occurrence of Text, or IndexNone */
    [[nodiscard]] int32 FindLast(FStringView Text, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return View().FindLast(Text, Case);
    }

    /** The first Count bytes, or fewer when the text is shorter */
    [[nodiscard]] FString Left(int32 Count) const { return FString(View().Left(Count)); }

    /** The last Count bytes, or fewer when the text is shorter */
    [[nodiscard]] FString Right(int32 Count) const { return FString(View().Right(Count)); }

    /** Count bytes from Start, or to the end when Count is omitted */
    [[nodiscard]] FString Mid(int32 Start, int32 Count = INT32_MAX) const { return FString(View().Mid(Start, Count)); }

    /** Everything except the last Count bytes */
    [[nodiscard]] FString LeftChop(int32 Count) const { return FString(View().LeftChop(Count)); }

    /** Everything except the first Count bytes */
    [[nodiscard]] FString RightChop(int32 Count) const { return FString(View().RightChop(Count)); }

    /** The text without leading and trailing whitespace */
    [[nodiscard]] FString TrimStartAndEnd() const { return FString(View().TrimStartAndEnd()); }

    /** A copy with ASCII letters in uppercase; other bytes unchanged */
    [[nodiscard]] FString ToUpper() const;

    /** A copy with ASCII letters in lowercase; other bytes unchanged */
    [[nodiscard]] FString ToLower() const;

    /** A copy with every occurrence of From replaced by To */
    [[nodiscard]] FString Replace(FStringView From, FStringView To, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const;

    /**
     * The pieces between occurrences of Delimiter. "a,b,,c" split on "," gives "a", "b",
     * "", "c". With bCullEmpty, empty pieces are left out
     */
    [[nodiscard]] TArray<FString> Split(FStringView Delimiter, bool bCullEmpty = false) const;

    /** The text as a whole number, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<int64> ToInt64() const { return View().ToInt64(); }

    /** The text as a whole number that fits in an int32, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<int32> ToInt32() const { return View().ToInt32(); }

    /** The text as a floating-point number, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<double> ToDouble() const { return View().ToDouble(); }

    /** The text as a single-precision number, rounded once from the text, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<float> ToFloat() const { return View().ToFloat(); }

    /** The text as a standard string, for calls into the standard library */
    [[nodiscard]] const std::string& ToStdString() const { return Data; }

    /** A hash of the text, for hashed containers */
    [[nodiscard]] uint64 GetTypeHash() const { return View().GetTypeHash(); }

    /** True when both texts are the same */
    [[nodiscard]] friend bool operator==(const FString& A, const FString& B) { return A.Data == B.Data; }

    /** True when both texts are the same */
    [[nodiscard]] friend bool operator==(const FString& A, FStringView B) { return A.View() == B; }

    /** True when both texts are the same */
    [[nodiscard]] friend bool operator==(const FString& A, const char* B) { return A.View() == FStringView(B); }

    /** Byte-wise order of two texts */
    [[nodiscard]] friend std::strong_ordering operator<=>(const FString& A, const FString& B) { return A.Data <=> B.Data; }

    /** A and B joined */
    [[nodiscard]] friend FString operator+(const FString& A, const FString& B) { return Concatenate(A, B); }

    /** A and B joined */
    [[nodiscard]] friend FString operator+(const FString& A, FStringView B) { return Concatenate(A, B); }

    /** A and B joined */
    [[nodiscard]] friend FString operator+(FStringView A, const FString& B) { return Concatenate(A, B); }

    /** A and B joined */
    [[nodiscard]] friend FString operator+(const FString& A, const char* B) { return Concatenate(A, FStringView(B)); }

    /** A and B joined */
    [[nodiscard]] friend FString operator+(const char* A, const FString& B) { return Concatenate(FStringView(A), B); }

    /** A with B added at the end */
    [[nodiscard]] friend FString operator+(const FString& A, char B)
    {
        FString Result = A;
        Result.AppendChar(B);
        return Result;
    }

    /** The first byte, for range-based for loops */
    [[nodiscard]] char* begin() { return Data.data(); }

    /** One past the last byte, for range-based for loops */
    [[nodiscard]] char* end() { return Data.data() + Data.size(); }

    /** The first byte, for range-based for loops */
    [[nodiscard]] const char* begin() const { return Data.data(); }

    /** One past the last byte, for range-based for loops */
    [[nodiscard]] const char* end() const { return Data.data() + Data.size(); }

private:
    /** A and B joined, with one allocation */
    [[nodiscard]] static FString Concatenate(FStringView A, FStringView B)
    {
        FString Result;
        Result.Reserve(A.Len() + B.Len());
        Result.Append(A);
        Result.Append(B);
        return Result;
    }

private: // Variables
    /** The UTF-8 bytes */
    std::string Data;
};

// Lets FString values appear in format strings
template <>
struct std::formatter<FString> : std::formatter<std::string_view>
{
    /** Writes the text */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(const FString& Value, FormatContextType& Context) const
    {
        return std::formatter<std::string_view>::format(Value.View().ToStdView(), Context);
    }
};
