#include "Strings/FString.h"

#include "Strings/Library/FChar.h"

#include <charconv>
#include <system_error>

TOptional<int64> FStringView::ToInt64() const
{
    int64 Number = 0;
    const char* const First = GetData();
    const char* const Last = First + Len();
    const std::from_chars_result Result = std::from_chars(First, Last, Number);
    if (IsEmpty() || Result.ec != std::errc{} || Result.ptr != Last)
    {
        return {};
    }
    return Number;
}

TOptional<double> FStringView::ToDouble() const
{
    double Number = 0.0;
    const char* const First = GetData();
    const char* const Last = First + Len();
    const std::from_chars_result Result = std::from_chars(First, Last, Number);
    if (IsEmpty() || Result.ec != std::errc{} || Result.ptr != Last)
    {
        return {};
    }
    return Number;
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

FString FString::ToUpper() const
{
    FString Result = *this;
    for (char& Character : Result)
    {
        Character = FChar::ToUpper(Character);
    }
    return Result;
}

FString FString::ToLower() const
{
    FString Result = *this;
    for (char& Character : Result)
    {
        Character = FChar::ToLower(Character);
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
