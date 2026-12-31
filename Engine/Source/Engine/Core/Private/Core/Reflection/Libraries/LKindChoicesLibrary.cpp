#include "Core/Reflection/Libraries/LKindChoicesLibrary.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"

TArray<FKindChoice> LKindChoicesLibrary::Gather(const FKindInfo& Kind)
{
    TArray<FKindChoice> Choices;
    for (const FKindEntry& Entry : Kind.GetEntries())
    {
        const FKindInfo* const Inner = FindInner(Entry);
        if (Inner == nullptr)
        {
            Choices.Add(FKindChoice(&Entry));
            continue;
        }
        for (const FKindEntry& Each : Inner->GetEntries())
        {
            Choices.Add(FKindChoice(&Entry, &Each));
        }
    }
    Choices.StableSort([](const FKindChoice& A, const FKindChoice& B)
    {
        const FStructInfo& First = A.GetStruct();
        const FStructInfo& Second = B.GetStruct();
        return First.Category != Second.Category ? First.Category < Second.Category : First.DisplayName < Second.DisplayName;
    });
    return Choices;
}

TOptional<FKindChoice> LKindChoicesLibrary::Find(const FKindInfo& Kind, FStringView Name)
{
    const int32 Dot = Name.FindChar('.');
    FKindChoice Choice;
    Choice.Type = Kind.Find(Dot != IndexNone ? Name.Left(Dot) : Name);
    if (Choice.Type == nullptr || Dot == IndexNone)
    {
        return Choice.Type != nullptr ? TOptional<FKindChoice>(Choice) : TOptional<FKindChoice>();
    }
    const FKindInfo* const Inner = FindInner(*Choice.Type);
    Choice.Inner = Inner != nullptr ? Inner->Find(Name.Mid(Dot + 1)) : nullptr;
    return Choice.Inner != nullptr ? TOptional<FKindChoice>(Choice) : TOptional<FKindChoice>();
}

FString LKindChoicesLibrary::GetName(const FKindInfo& Kind, const FAnyValue& Value)
{
    FKindChoice Choice;
    Choice.Type = Value.IsSet() ? Kind.FindByStruct(*Value.GetStruct()) : nullptr;
    if (Choice.Type == nullptr)
    {
        return FString();
    }
    const FAnyValue& Shown = Value.GetShown();
    Choice.Inner = &Shown != &Value ? FindInner(*Choice.Type)->FindByStruct(*Shown.GetStruct()) : nullptr;
    return Choice.GetName();
}

const FKindInfo* LKindChoicesLibrary::FindInner(const FKindEntry& Entry)
{
    const FStructInfo& Struct = *Entry.Type->Struct;
    return Struct.Shows.IsEmpty() ? nullptr : LReflectionLibrary::FindProperty(Struct, Struct.Shows)->Kind;
}
