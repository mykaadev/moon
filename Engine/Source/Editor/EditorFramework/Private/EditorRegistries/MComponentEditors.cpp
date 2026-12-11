#include "EditorRegistries/MComponentEditors.h"

void MComponentEditors::Add(FComponentEditorDesc Desc)
{
    const FComponentEditorDesc* const Found = Find(Desc.Component);
    const int32 FoundIndex = Found != nullptr ? static_cast<int32>(Found - Descs.GetData()) : -1;
    CheckRegister(Desc.Component, Found != nullptr ? &Found->Component : nullptr, FoundIndex >= 0 ? FStringView(Modules[FoundIndex]) : FStringView());
    Descs.Add(MoveTemp(Desc));
    Modules.Add(FString(GetRegisteringModule()));
}

const FComponentEditorDesc* MComponentEditors::Find(FName Component) const
{
    return Descs.FindByPredicate([Component](const FComponentEditorDesc& Desc)
    {
        return Desc.Component == Component;
    });
}
