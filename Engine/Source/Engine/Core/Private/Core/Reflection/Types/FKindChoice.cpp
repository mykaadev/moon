#include "Core/Reflection/Types/FKindChoice.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"

FString FKindChoice::GetName() const
{
    return Inner != nullptr ? FString::Format("{}.{}", Type->Name, Inner->Name) : Type->Name;
}

bool FKindChoice::IsIn(const FAnyValue& Value) const
{
    return Value.GetStruct() == Type->Type->Struct && Value.GetShown().GetStruct() == &GetStruct();
}

void FKindChoice::PutIn(FAnyValue& Value) const
{
    if (Inner == nullptr)
    {
        Value.ChangeType(*Type->Type);
        return;
    }
    if (Value.GetStruct() != Type->Type->Struct)
    {
        Value.SetType(*Type->Type);
    }
    const FStructInfo& Outer = *Type->Type->Struct;
    static_cast<FAnyValue*>(LReflectionLibrary::FindProperty(Outer, Outer.Shows)->GetAddress(Value.GetAddress()))->ChangeType(*Inner->Type);
}
