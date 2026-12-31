#include "Core/Reflection/Types/FAnyValue.h"

#include "Core/Reflection/Libraries/LReflectionLibrary.h"

FAnyValue::FAnyValue(const FAnyValue& Other)
    : Type(Other.Type)
    , Object(Other.Object != nullptr ? Other.Type->CopyObject(Other.Object) : nullptr)
    , KeptText(Other.KeptText)
    , Problem(Other.Problem)
{
}

FAnyValue::FAnyValue(FAnyValue&& Other) noexcept
    : Type(Other.Type)
    , Object(Other.Object)
    , KeptText(MoveTemp(Other.KeptText))
    , Problem(MoveTemp(Other.Problem))
{
    Other.Type = nullptr;
    Other.Object = nullptr;
}

FAnyValue& FAnyValue::operator=(const FAnyValue& Other)
{
    // The copy is whole before anything goes, as Other may be inside the object of this one
    FAnyValue Copy = Other;
    *this = MoveTemp(Copy);
    return *this;
}

FAnyValue& FAnyValue::operator=(FAnyValue&& Other) noexcept
{
    // Taken first, as Other may be inside the object of this one, which goes with Taken
    FAnyValue Taken = MoveTemp(Other);
    Swap(Type, Taken.Type);
    Swap(Object, Taken.Object);
    Swap(KeptText, Taken.KeptText);
    Swap(Problem, Taken.Problem);
    return *this;
}

bool FAnyValue::operator==(const FAnyValue& Other) const
{
    if (GetStruct() != Other.GetStruct() || KeptText != Other.KeptText)
    {
        return false;
    }
    if (Object == nullptr)
    {
        return true;
    }
    for (const FPropertyInfo& Property : Type->Struct->Properties)
    {
        if (!LReflectionLibrary::IsEqual(Property, Object, Other.Object))
        {
            return false;
        }
    }
    return true;
}

const FAnyValue& FAnyValue::GetShown() const
{
    if (Object == nullptr || Type->Struct->Shows.IsEmpty())
    {
        return *this;
    }
    const FPropertyInfo& Shown = *LReflectionLibrary::FindProperty(*Type->Struct, Type->Struct->Shows);
    const FAnyValue& Value = *static_cast<const FAnyValue*>(Shown.GetAddress(Object));
    return Value.IsSet() ? Value : *this;
}

void FAnyValue::Reset()
{
    DestroyObject();
    Type = nullptr;
    Object = nullptr;
    KeptText = FString();
    Problem = FString();
}

void FAnyValue::SetType(const FKindType& NewType)
{
    SetObject(NewType, NewType.Struct->MakeNew());
}

void FAnyValue::ChangeType(const FKindType& NewType)
{
    void* const NewObject = NewType.Struct->MakeNew();
    if (Object != nullptr)
    {
        LReflectionLibrary::CopyShared(*NewType.Struct, NewObject, *Type->Struct, Object);
    }
    SetObject(NewType, NewObject);
}

void FAnyValue::Keep(FString Text, FString Why)
{
    KeptText = MoveTemp(Text);
    Problem = MoveTemp(Why);
}

void FAnyValue::SetObject(const FKindType& NewType, void* NewObject)
{
    Reset();
    Type = &NewType;
    Object = NewObject;
}

void FAnyValue::DestroyObject()
{
    if (Object != nullptr)
    {
        Type->Struct->Destroy(Object);
    }
}
