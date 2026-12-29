#include "GameUI/Types/FWidgetValues.h"

#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"

FWidgetValues::FWidgetValues(const FWidgetBindings& InOwn, const SLocalizationSubsystem& InLocalization, const TArray<FWidgetValues>* InAll, int32 InOuter)
    : Own(&InOwn), Localization(&InLocalization), All(InAll), Outer(InOuter)
{
}

TOptional<FString> FWidgetValues::FindText(FStringView Name) const
{
    for (const FWidgetValues* At = this; At != nullptr; At = At->GetOuter())
    {
        if (const FText* const Text = At->Own->LocalizedTexts.Find(Name))
        {
            return Localization->GetText(*Text);
        }
        if (const FString* const Text = At->Own->Texts.Find(Name))
        {
            return *Text;
        }
    }
    return {};
}

bool FWidgetValues::IsOn(FStringView Name) const
{
    if (Name.IsEmpty())
    {
        return true;
    }
    const bool bNot = Name.StartsWith("!");
    const bool* const Flag = Find(&FWidgetBindings::Flags, bNot ? Name.Mid(1) : Name);
    return (Flag != nullptr && *Flag) != bNot;
}

FString FWidgetValues::Fill(FStringView Words, FStringView Language) const
{
    return LTextFormatLibrary::Format(Words, Language, [this](FStringView Name) -> TOptional<FTextValue>
    {
        TOptional<FString> Text = FindText(Name);
        if (!Text.IsSet())
        {
            return {};
        }
        FTextValue Value;
        Value.Words = MoveTemp(*Text);
        return Value;
    });
}
