#include "Rendering/Registries/MRenderViewRegistry.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"

const FRenderViewDesc MRenderViewRegistry::Lit(FName::FromRuntime(LRenderViewsLibrary::LitMode), "Lit");
const FRenderViewDesc MRenderViewRegistry::Unlit("unlit", "Unlit", FViewLook(EViewColor::Unlit, ETonemapMode::Raw));

const FRenderViewDesc& MRenderViewRegistry::FindMode(FStringView Name) const
{
    const FRenderViewDesc* const Found = FindDesc(FName::FromRuntime(Name));
    return Found != nullptr ? *Found : Lit;
}
