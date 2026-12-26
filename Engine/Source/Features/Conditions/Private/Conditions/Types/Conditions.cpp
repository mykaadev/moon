#include "Conditions/Types/Conditions.h"

#include "Conditions/Libraries/LConditionsLibrary.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"

bool FValueCondition::IsTrue(const FConditionRun& Run) const
{
    const FNamedValue* const Value = Run.FindValue(Name);
    if (Value == nullptr)
    {
        return false;
    }
    if (Value->Kind == EValueKind::Trigger && Value->IsOn() && Run.UsedTriggers != nullptr)
    {
        Run.UsedTriggers->Add(static_cast<int32>(Value - Run.Values.GetData()));
    }

    // Most rules compare numbers, in every step, so these need no text
    if (Value->Kind == EValueKind::Number)
    {
        if (const TOptional<float> Than = With.ToFloat(); Than.IsSet())
        {
            return LEntityPropertiesLibrary::Compare(Value->Number.X, Is, *Than);
        }
    }
    return LEntityPropertiesLibrary::Compare(Value->ToText(), Is, With);
}

FString FValueCondition::GetText() const
{
    return LConditionsLibrary::GetComparisonText(Name, Is, With);
}

FString FValueCondition::GetNow(const FConditionRun& Run) const
{
    const FNamedValue* const Value = Run.FindValue(Name);
    return Value != nullptr ? Value->ToText() : FString("no such value");
}

FString FValueCondition::FindProblem() const
{
    return Name.IsEmpty() ? "has a condition without a value to look at" : FString();
}

void FValueCondition::AddValueNames(TArray<FString>& Out) const
{
    if (!Name.IsEmpty())
    {
        Out.Add(Name);
    }
}

bool FPropertyCondition::IsTrue(const FConditionRun& Run) const
{
    const TResult<FString> Now = LEntityPropertiesLibrary::ReadText(Run.FindEntity(Who), Property);
    return Now.IsOk() && LEntityPropertiesLibrary::Compare(*Now, Is, With);
}

FString FPropertyCondition::GetText() const
{
    // The last words say enough: "Health.Now", not each struct on the way
    const TArray<FString> Names = Property.Split(".");
    const FString Short = Names.Num() > 2 ? FString::Format("{}.{}", Names[Names.Num() - 2], Names.Last()) : Property;
    return LConditionsLibrary::GetComparisonText(Who.IsEmpty() ? Short : FString::Format("{} {}", Who, Short), Is, With);
}

FString FPropertyCondition::GetNow(const FConditionRun& Run) const
{
    const TResult<FString> Now = LEntityPropertiesLibrary::ReadText(Run.FindEntity(Who), Property);
    return Now.IsOk() ? *Now : Now.GetError().Message;
}

FString FPropertyCondition::FindProblem() const
{
    return Property.IsEmpty() ? "has a condition without a property to look at" : FString();
}

bool FNearCondition::IsTrue(const FConditionRun& Run) const
{
    const TOptional<float> Away = FindDistance(Run);
    return Away.IsSet() && *Away <= Distance;
}

FString FNearCondition::GetText() const
{
    return FString::Format("{} within {} cm", Who, Distance);
}

FString FNearCondition::GetNow(const FConditionRun& Run) const
{
    const TOptional<float> Away = FindDistance(Run);
    return Away.IsSet() ? FString::Format("{:.0f} cm", *Away) : FString::Format("no entity '{}'", Who);
}

FString FNearCondition::FindProblem() const
{
    return Who.IsEmpty() ? "has a condition without an entity that has to be near" : FString();
}

TOptional<float> FNearCondition::FindDistance(const FConditionRun& Run) const
{
    const FEntity Other = Who.IsEmpty() ? FEntity() : Run.FindEntity(Who);
    if (!Other.IsValid())
    {
        return {};
    }
    return (Other.ComputeWorldTransform().Location - Run.Entity.ComputeWorldTransform().Location).Length();
}

bool FAllCondition::IsTrue(const FConditionRun& Run) const
{
    return LConditionsLibrary::AreTrue(Conditions, Run);
}

FString FAllCondition::GetText() const
{
    return FString::Format("({})", LConditionsLibrary::GetText(Conditions));
}

FString FAllCondition::GetNow(const FConditionRun& Run) const
{
    return LConditionsLibrary::Explain(Conditions, Run);
}

FString FAllCondition::FindProblem() const
{
    return Conditions.IsEmpty() ? "has an All Of without conditions" : LConditionsLibrary::FindProblem(Conditions);
}

void FAllCondition::AddValueNames(TArray<FString>& Out) const
{
    LConditionsLibrary::AddValueNames(Conditions, Out);
}

bool FAnyCondition::IsTrue(const FConditionRun& Run) const
{
    return Conditions.ContainsByPredicate([&Run](const TAnyOf<FCondition>& Condition)
    {
        return Condition.IsSet() && Condition.Get()->IsTrue(Run);
    });
}

FString FAnyCondition::GetText() const
{
    return FString::Format("({})", LConditionsLibrary::GetText(Conditions, " or "));
}

FString FAnyCondition::GetNow(const FConditionRun& Run) const
{
    return LConditionsLibrary::Explain(Conditions, Run);
}

FString FAnyCondition::FindProblem() const
{
    return Conditions.IsEmpty() ? "has an Any Of without conditions, which never holds" : LConditionsLibrary::FindProblem(Conditions);
}

void FAnyCondition::AddValueNames(TArray<FString>& Out) const
{
    LConditionsLibrary::AddValueNames(Conditions, Out);
}

bool FNotCondition::IsTrue(const FConditionRun& Run) const
{
    return Condition.IsSet() && !Condition.Get()->IsTrue(Run);
}

FString FNotCondition::GetText() const
{
    return FString::Format("not {}", Condition.IsSet() ? Condition.Get()->GetText() : FString("nothing"));
}

FString FNotCondition::GetNow(const FConditionRun& Run) const
{
    return Condition.IsSet() ? Condition.Get()->GetNow(Run) : FString();
}

FString FNotCondition::FindProblem() const
{
    return Condition.IsSet() ? Condition.Get()->FindProblem() : FString("has a Not without a condition");
}

void FNotCondition::AddValueNames(TArray<FString>& Out) const
{
    if (Condition.IsSet())
    {
        Condition.Get()->AddValueNames(Out);
    }
}
