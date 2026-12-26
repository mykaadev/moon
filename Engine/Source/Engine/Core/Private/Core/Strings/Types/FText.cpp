#include "Core/Strings/Types/FText.h"

#include "Core/Misc/Libraries/LHashLibrary.h"
#include "Core/Strings/Types/FTextArgument.h"

struct FText::FContent final
{
    /** The key; empty for a text without one */
    FString Key;

    /** The category */
    FString Category;

    /** The words in the source language */
    FString Source;

    /** The values of the placeholders */
    TArray<FTextArgument> Arguments;

    /** True when both hold the same */
    [[nodiscard]] bool operator==(const FContent& Other) const = default;
};

FText::FText(const FTextLiteral& Literal)
{
    const TSharedPtr<FContent> Made = MakeShared<FContent>();
    Made->Key = FString(Literal.GetKey());
    Made->Category = Made->Key.Left(Literal.GetKey().FindLastChar('.'));
    Made->Source = FString(Literal.GetSource());
    Content = Made;
}

FText FText::FromSource(FStringView Source, FStringView Category)
{
    const TSharedPtr<FContent> Made = MakeShared<FContent>();
    Made->Category = FString(Category);
    Made->Source = FString(Source);
    FText Text;
    Text.Content = Made;
    return Text;
}

FText FText::With(FStringView Name, FStringView Value, FStringView Form) const
{
    FTextArgument Argument;
    Argument.Name = FString(Name);
    Argument.Value = FString(Value);
    Argument.Form = FString(Form);
    return WithArgument(MoveTemp(Argument));
}

FText FText::With(FStringView Name, const FText& Value, FStringView Form) const
{
    FTextArgument Argument;
    Argument.Name = FString(Name);
    Argument.Text = Value;
    Argument.Form = FString(Form);
    return WithArgument(MoveTemp(Argument));
}

FText FText::WithArgument(FTextArgument Argument) const
{
    const TSharedPtr<FContent> Made = Content.IsValid() ? MakeShared<FContent>(*Content) : MakeShared<FContent>();
    Made->Arguments.RemoveAll([&Argument](const FTextArgument& Known)
    {
        return Known.Name == Argument.Name;
    });
    Made->Arguments.Add(MoveTemp(Argument));
    FText Text;
    Text.Content = Made;
    return Text;
}

FStringView FText::GetKey() const
{
    return Content.IsValid() ? FStringView(Content->Key) : FStringView();
}

FStringView FText::GetCategory() const
{
    return Content.IsValid() ? FStringView(Content->Category) : FStringView();
}

FStringView FText::GetSource() const
{
    return Content.IsValid() ? FStringView(Content->Source) : FStringView();
}

const FTextArgument* FText::FindArgument(FStringView Name) const
{
    return !Content.IsValid() ? nullptr : Content->Arguments.FindByPredicate([Name](const FTextArgument& Argument)
    {
        return Argument.Name == Name;
    });
}

FString FText::GetId() const
{
    return GetKey().IsEmpty() ? MakeId(GetCategory(), GetSource()) : FString(GetKey());
}

FString FText::MakeId(FStringView Category, FStringView Source)
{
    // Files keep this hash, so it is one that is the same on every computer
    const TArrayView<const uint8> Bytes = TArrayView<const uint8>(reinterpret_cast<const uint8*>(Source.GetData()), Source.Len());
    return FString::Format("{}#{:016x}", Category, LHashLibrary::Bytes(0, Bytes));
}

bool FText::operator==(const FText& Other) const
{
    return Content == Other.Content || (Content.IsValid() && Other.Content.IsValid() && *Content == *Other.Content);
}
