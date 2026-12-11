#include "EditorRegistries/MAssetEditors.h"

void MAssetEditors::Register(FAssetEditorDesc Desc)
{
    const FAssetEditorDesc* const Found = Find(Desc.Kind);
    const int32 FoundIndex = Found != nullptr ? static_cast<int32>(Found - Descs.GetData()) : -1;
    CheckRegister(Desc.Kind, Found != nullptr ? &Found->Kind : nullptr, FoundIndex >= 0 ? FStringView(Modules[FoundIndex]) : FStringView());
    Descs.Add(MoveTemp(Desc));
    Modules.Add(FString(GetRegisteringModule()));
}

const FAssetEditorDesc* MAssetEditors::Find(FName Kind) const
{
    return Descs.FindByPredicate([Kind](const FAssetEditorDesc& Desc)
    {
        return Desc.Kind == Kind;
    });
}
