#include "Conditions/Libraries/LConditionsLibrary.h"

bool LConditionsLibrary::AreTrue(TArrayView<const TAnyOf<FCondition>> Conditions, const FConditionRun& Run)
{
    for (const TAnyOf<FCondition>& Condition : Conditions)
    {
        if (!Condition.IsSet() || !Condition.Get()->IsTrue(Run))
        {
            return false;
        }
    }
    return true;
}

FString LConditionsLibrary::GetText(TArrayView<const TAnyOf<FCondition>> Conditions, FStringView Between)
{
    TArray<FString> Texts;
    for (const TAnyOf<FCondition>& Condition : Conditions)
    {
        Texts.Add(Condition.IsSet() ? Condition.Get()->GetText() : FString("nothing"));
    }
    return FString::Join(Texts, Between);
}

FString LConditionsLibrary::FindProblem(TArrayView<const TAnyOf<FCondition>> Conditions)
{
    for (const TAnyOf<FCondition>& Condition : Conditions)
    {
        const FString Problem = Condition.IsSet() ? Condition.Get()->FindProblem() : FString("has a condition without a type, which never holds");
        if (!Problem.IsEmpty())
        {
            return Problem;
        }
    }
    return FString();
}

void LConditionsLibrary::AddValueNames(TArrayView<const TAnyOf<FCondition>> Conditions, TArray<FString>& Out)
{
    for (const TAnyOf<FCondition>& Condition : Conditions)
    {
        if (Condition.IsSet())
        {
            Condition.Get()->AddValueNames(Out);
        }
    }
}

FString LConditionsLibrary::Explain(TArrayView<const TAnyOf<FCondition>> Conditions, const FConditionRun& Run)
{
    TArray<FString> Texts;
    for (const TAnyOf<FCondition>& Condition : Conditions)
    {
        if (Condition.IsSet() && Condition.Get()->IsTrue(Run))
        {
            continue;
        }
        const FString Now = Condition.IsSet() ? Condition.Get()->GetNow(Run) : FString();
        const FString Text = Condition.IsSet() ? Condition.Get()->GetText() : FString("nothing");
        Texts.Add(Now.IsEmpty() ? Text : FString::Format("{} ({} now)", Text, Now));
    }
    return FString::Join(Texts, ", ");
}

FString LConditionsLibrary::GetComparisonText(FStringView What, EComparison How, FStringView With)
{
    if ((How == EComparison::Equal && With == "true") || (How == EComparison::NotEqual && With == "false"))
    {
        return FString(What);
    }
    if ((How == EComparison::Equal && With == "false") || (How == EComparison::NotEqual && With == "true"))
    {
        return FString::Format("not {}", What);
    }
    FStringView Sign = "=";
    switch (How)
    {
    case EComparison::Equal:    Sign = "="; break;
    case EComparison::NotEqual: Sign = "\xE2\x89\xA0"; break;
    case EComparison::More:     Sign = ">"; break;
    case EComparison::Less:     Sign = "<"; break;
    case EComparison::AtLeast:  Sign = "\xE2\x89\xA5"; break;
    case EComparison::AtMost:   Sign = "\xE2\x89\xA4"; break;
    }
    return FString::Format("{} {} {}", What, Sign, With);
}
