#include "Rendering/MRenderViews.h"

#include "Rendering/Library/FRenderViews.h"

const FRenderViewDesc MRenderViews::Lit(FName::FromRuntime(FRenderViews::LitMode), "Lit", ESceneViewMode::Lit);

const FRenderViewDesc& MRenderViews::FindMode(FStringView Name) const
{
    const FRenderViewDesc* const Found = FindDesc(FName::FromRuntime(Name));
    return Found != nullptr ? *Found : Lit;
}
