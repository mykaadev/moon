#include "Core/Strings/Types/FString.h"

#include "Core/Strings/Libraries/LCharLibrary.h"

#include <charconv>
#include <system_error>

// Reads numbers from text with the standard library's exact, locale-free parser
class LStringNumbersLibrary final
{
public: // Functions
    LStringNumbersLibrary() = delete;

    /** Text as a NumberType, when all of it is exactly one that fits */
    template <typename NumberType>
    [[nodiscard]] static TOptional<NumberType> Parse(FStringView Text)
    {
        NumberType Number = NumberType();
        const char* const Last = Text.GetData() + Text.Len();
        const std::from_chars_result Result = std::from_chars(Text.GetData(), Last, Number);
        if (Text.IsEmpty() || Result.ec != std::errc{} || Result.ptr != Last)
        {
            return {};
        }
        return Number;
    }
};

TOptional<int64> FStringView::ToInt64() const
{
    return LStringNumbersLibrary::Parse<int64>(*this);
}

TOptional<int32> FStringView::ToInt32() const
{
    return LStringNumbersLibrary::Parse<int32>(*this);
}

TOptional<double> FStringView::ToDouble() const
{
    return LStringNumbersLibrary::Parse<double>(*this);
}

TOptional<float> FStringView::ToFloat() const
{
    return LStringNumbersLibrary::Parse<float>(*this);
}

TOptional<bool> FStringView::ToBool() const
{
    static constexpr FStringView TrueWords[] = {"true", "1", "on", "yes"};
    static constexpr FStringView FalseWords[] = {"false", "0", "off", "no"};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        if (Equals(TrueWords[Index], ECaseSensitivity::Insensitive))
        {
            return true;
        }
        if (Equals(FalseWords[Index], ECaseSensitivity::Insensitive))
        {
            return false;
        }
    }
    return {};
}

FString FString::Join(TArrayView<const FString> Parts, FStringView Separator)
{
    FString Result;
    for (int32 Index = 0; Index < Parts.Num(); ++Index)
    {
        if (Index > 0)
        {
            Result.Append(Separator);
        }
        Result.Append(Parts[Index]);
    }
    return Result;
}

FString FString::FormatCount(int64 Count, FStringView Singular, FStringView Plural)
{
    return Format("{} {}", GroupDigits(Count), Count == 1 ? Singular : Plural);
}

FString FString::GroupDigits(int64 Count)
{
    const FString Digits = Format("{}", Count);
    const int32 First = Count < 0 ? 1 : 0;
    FString Grouped(Digits.Left(First));
    for (int32 Index = First; Index < Digits.Len(); ++Index)
    {
        if (Index > First && (Digits.Len() - Index) % 3 == 0)
        {
            Grouped += ',';
        }
        Grouped += Digits[Index];
    }
    return Grouped;
}

FString FString::ToUpper() const
{
    FString Result = *this;
    for (char& Character : Result)
    {
        Character = LCharLibrary::ToUpper(Character);
    }
    return Result;
}

FString FString::ToLower() const
{
    FString Result = *this;
    for (char& Character : Result)
    {
        Character = LCharLibrary::ToLower(Character);
    }
    return Result;
}

FString FString::Replace(FStringView From, FStringView To, ECaseSensitivity Case) const
{
    if (From.IsEmpty())
    {
        return *this;
    }

    const FStringView Source = View();
    FString Result;
    Result.Reserve(Len());

    int32 Position = 0;
    while (true)
    {
        const int32 Found = Source.Find(From, Case, Position);
        if (Found == IndexNone)
        {
            Result.Append(Source.Mid(Position));
            break;
        }
        Result.Append(Source.Mid(Position, Found - Position));
        Result.Append(To);
        Position = Found + From.Len();
    }
    return Result;
}

TArray<FString> FString::Split(FStringView Delimiter, bool bCullEmpty) const
{
    TArray<FString> Parts;
    const FStringView Source = View();

    if (Delimiter.IsEmpty())
    {
        if (!bCullEmpty || !Source.IsEmpty())
        {
            Parts.Add(*this);
        }
        return Parts;
    }

    int32 Position = 0;
    while (true)
    {
        const int32 Found = Source.Find(Delimiter, ECaseSensitivity::Sensitive, Position);
        const FStringView Part = Found == IndexNone ? Source.Mid(Position) : Source.Mid(Position, Found - Position);
        if (!bCullEmpty || !Part.IsEmpty())
        {
            Parts.Add(FString(Part));
        }
        if (Found == IndexNone)
        {
            break;
        }
        Position = Found + Delimiter.Len();
    }
    return Parts;
}
