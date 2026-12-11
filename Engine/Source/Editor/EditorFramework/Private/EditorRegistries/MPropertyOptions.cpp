#include "EditorRegistries/MPropertyOptions.h"

void MPropertyOptions::Register(FPropertyOptionsDesc Desc)
{
    const FPropertyOptionsDesc* const Found = Find(Desc.Name);
    const int32 FoundIndex = Found != nullptr ? static_cast<int32>(Found - Descs.GetData()) : -1;
    CheckRegister(Desc.Name, Found != nullptr ? &Found->Name : nullptr, FoundIndex >= 0 ? FStringView(Modules[FoundIndex]) : FStringView());
    Descs.Add(MoveTemp(Desc));
    Modules.Add(FString(GetRegisteringModule()));
}

const FPropertyOptionsDesc* MPropertyOptions::Find(FName Name) const
{
    return Descs.FindByPredicate([Name](const FPropertyOptionsDesc& Desc)
    {
        return Desc.Name == Name;
    });
}
