#include "Rendering/MRenderViews.h"

#include "Debug/MDebugCategories.h"
#include "Modules/MRegistries.h"
#include "Rendering/Library/FRenderViews.h"

const FRenderViewDesc MRenderViews::Lit = {
    .Name = FName::FromRuntime(FRenderViews::LitMode), .Label = "Lit", .Output = ESceneViewMode::Lit, .BarOrder = 1};

void MRenderViews::Register(FRenderViewDesc Desc)
{
    MRegistries* const Owner = GetRegistries();
    ENGINE_CHECKF(Owner != nullptr, "The view mode '{}' is registered in a registry made on its own. Make it through the registries.",
        Desc.Name.GetText());
    Owner->Get<MDebugCategories>().Register({.Name = Desc.Name,
        .Label = Desc.Label,
        .Group = "View Mode",
        .bMode = true,
        .BarOrder = Desc.BarOrder,
        .Legend = FRenderViews::GetLegend(Desc)});
    TKeyedRegistry::Register(MoveTemp(Desc));
}

const FRenderViewDesc& MRenderViews::FindMode(FStringView Name) const
{
    const FRenderViewDesc* const Found = Find(FName::FromRuntime(Name));
    return Found != nullptr ? *Found : Lit;
}
