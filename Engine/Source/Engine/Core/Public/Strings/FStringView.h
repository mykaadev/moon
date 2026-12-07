#pragma once

#include "CoreTypes.h"
#include "Misc/Library/FCheck.h"
#include "Strings/Library/FChar.h"
#include "Templates/TOptional.h"

#include <compare>
#include <cstdint>
#include <format>
#include <functional>
#include <string_view>

// How text comparisons treat letter case
enum class ECaseSensitivity : uint8
{
    Sensitive,
    Insensitive, // Compares ASCII letters without regard to case
};

// A read-only view of UTF-8 text that someone else owns: a string literal, a string
// object, or part of either. Cheap to copy and to pass by value. The text must outlive
// the view, and it does not always end with a null character
//
//     void Greet(FStringView Name);
//     Greet("World");          // a literal
//     Greet(PlayerName);       // an FString
class FStringView final
{
public: // Functions
    /** Constructor */
    constexpr FStringView() = default;

    /** Constructor */
    constexpr FStringView(const char* Text)
        : View(Text != nullptr ? std::string_view(Text) : std::string_view())
    {
    }

    /** Constructor */
    constexpr FStringView(const char* Text, int32 Length)
        : View(Text, static_cast<std::size_t>(Length))
    {
    }

    /** Constructor */
    constexpr explicit FStringView(std::string_view InView)
        : View(InView)
    {
    }

    /** Length in bytes */
    [[nodiscard]] constexpr int32 Len() const { return static_cast<int32>(View.size()); }

    /** True when the text has no bytes */
    [[nodiscard]] constexpr bool IsEmpty() const { return View.empty(); }

    /** The first byte of the text. The text does not always end with a null character */
    [[nodiscard]] constexpr const char* GetData() const { return View.data(); }

    /** The byte at Index. Checks that Index is in range */
    [[nodiscard]] constexpr char operator[](int32 Index) const
    {
        ENGINE_CHECKF(Index >= 0 && Index < Len(), "String index {} is out of range (length {}).", Index, Len());
        return View[static_cast<std::size_t>(Index)];
    }

    /** True when both texts are the same */
    [[nodiscard]] constexpr bool Equals(FStringView Other, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        if (Len() != Other.Len())
        {
            return false;
        }
        return CompareRange(0, Other, Case);
    }

    /** True when the text begins with Prefix */
    [[nodiscard]] constexpr bool StartsWith(FStringView Prefix, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return Prefix.Len() <= Len() && CompareRange(0, Prefix, Case);
    }

    /** True when the text ends with Suffix */
    [[nodiscard]] constexpr bool EndsWith(FStringView Suffix, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return Suffix.Len() <= Len() && CompareRange(Len() - Suffix.Len(), Suffix, Case);
    }

    /** Index of the first occurrence of Text at or after StartIndex, or IndexNone */
    [[nodiscard]] constexpr int32 Find(FStringView Text, ECaseSensitivity Case = ECaseSensitivity::Sensitive, int32 StartIndex = 0) const
    {
        for (int32 Index = StartIndex < 0 ? 0 : StartIndex; Index + Text.Len() <= Len(); ++Index)
        {
            if (CompareRange(Index, Text, Case))
            {
                return Index;
            }
        }
        return IndexNone;
    }

    /** Index of the last occurrence of Text, or IndexNone */
    [[nodiscard]] constexpr int32 FindLast(FStringView Text, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        for (int32 Index = Len() - Text.Len(); Index >= 0; --Index)
        {
            if (CompareRange(Index, Text, Case))
            {
                return Index;
            }
        }
        return IndexNone;
    }

    /** Index of the first occurrence of Character, or IndexNone */
    [[nodiscard]] constexpr int32 FindChar(char Character) const
    {
        const std::size_t Position = View.find(Character);
        return Position == std::string_view::npos ? IndexNone : static_cast<int32>(Position);
    }

    /** Index of the last occurrence of Character, or IndexNone */
    [[nodiscard]] constexpr int32 FindLastChar(char Character) const
    {
        const std::size_t Position = View.rfind(Character);
        return Position == std::string_view::npos ? IndexNone : static_cast<int32>(Position);
    }

    /** True when Text occurs anywhere in the text */
    [[nodiscard]] constexpr bool Contains(FStringView Text, ECaseSensitivity Case = ECaseSensitivity::Sensitive) const
    {
        return Find(Text, Case) != IndexNone;
    }

    /** The first Count bytes, or fewer when the text is shorter */
    [[nodiscard]] constexpr FStringView Left(int32 Count) const
    {
        return FStringView(View.substr(0, static_cast<std::size_t>(ClampCount(Count))));
    }

    /** The last Count bytes, or fewer when the text is shorter */
    [[nodiscard]] constexpr FStringView Right(int32 Count) const
    {
        const int32 Clamped = ClampCount(Count);
        return FStringView(View.substr(View.size() - static_cast<std::size_t>(Clamped)));
    }

    /** Count bytes from Start, or to the end when Count is omitted */
    [[nodiscard]] constexpr FStringView Mid(int32 Start, int32 Count = INT32_MAX) const
    {
        const int32 First = Start < 0 ? 0 : Start;
        if (First >= Len())
        {
            return {};
        }
        return FStringView(View.substr(static_cast<std::size_t>(First), static_cast<std::size_t>(Count < 0 ? 0 : Count)));
    }

    /** Everything except the first Count bytes */
    [[nodiscard]] constexpr FStringView RightChop(int32 Count) const { return Mid(Count); }

    /** Everything except the last Count bytes */
    [[nodiscard]] constexpr FStringView LeftChop(int32 Count) const { return Left(Len() - ClampCount(Count)); }

    /** The text without leading whitespace */
    [[nodiscard]] constexpr FStringView TrimStart() const
    {
        int32 Start = 0;
        while (Start < Len() && FChar::IsWhitespace(View[static_cast<std::size_t>(Start)]))
        {
            ++Start;
        }
        return Mid(Start);
    }

    /** The text without leading and trailing whitespace */
    [[nodiscard]] constexpr FStringView TrimStartAndEnd() const
    {
        const FStringView Trimmed = TrimStart();
        int32 End = Trimmed.Len();
        while (End > 0 && FChar::IsWhitespace(Trimmed[End - 1]))
        {
            --End;
        }
        return Trimmed.Left(End);
    }

    /** The text as a whole number, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<int64> ToInt64() const;

    /** The text as a whole number that fits in an int32, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<int32> ToInt32() const;

    /** The text as a floating-point number, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<double> ToDouble() const;

    /** The text as a single-precision number, rounded once from the text, or nothing when it is not exactly one */
    [[nodiscard]] TOptional<float> ToFloat() const;

    /** The text as a standard string view, for calls into the standard library */
    [[nodiscard]] constexpr std::string_view ToStdView() const { return View; }

    /** A hash of the text, for hashed containers */
    [[nodiscard]] uint64 GetTypeHash() const { return std::hash<std::string_view>{}(View); }

    /** True when both texts are the same */
    [[nodiscard]] friend constexpr bool operator==(FStringView A, FStringView B) { return A.View == B.View; }

    /** Byte-wise order of two texts */
    [[nodiscard]] friend constexpr std::strong_ordering operator<=>(FStringView A, FStringView B) { return A.View <=> B.View; }

    /** The first byte, for range-based for loops */
    [[nodiscard]] constexpr const char* begin() const { return View.data(); }

    /** One past the last byte, for range-based for loops */
    [[nodiscard]] constexpr const char* end() const { return View.data() + View.size(); }

private:
    /** True when the bytes from Start match Other */
    [[nodiscard]] constexpr bool CompareRange(int32 Start, FStringView Other, ECaseSensitivity Case) const
    {
        for (int32 Index = 0; Index < Other.Len(); ++Index)
        {
            const char Mine = View[static_cast<std::size_t>(Start + Index)];
            const char Theirs = Other.View[static_cast<std::size_t>(Index)];
            const bool bSame = Case == ECaseSensitivity::Sensitive
                ? Mine == Theirs
                : FChar::ToLower(Mine) == FChar::ToLower(Theirs);
            if (!bSame)
            {
                return false;
            }
        }
        return true;
    }

    /** Count limited to the range 0 to Len() */
    [[nodiscard]] constexpr int32 ClampCount(int32 Count) const
    {
        return Count < 0 ? 0 : (Count > Len() ? Len() : Count);
    }

private: // Variables
    /** The viewed text */
    std::string_view View;
};

// Lets FStringView values appear in format strings
template <>
struct std::formatter<FStringView> : std::formatter<std::string_view>
{
    /** Writes the text */
    template <typename FormatContextType>
    typename FormatContextType::iterator format(FStringView Value, FormatContextType& Context) const
    {
        return std::formatter<std::string_view>::format(Value.ToStdView(), Context);
    }
};
