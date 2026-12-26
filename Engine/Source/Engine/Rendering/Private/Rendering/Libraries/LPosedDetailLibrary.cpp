#include "Rendering/Libraries/LPosedDetailLibrary.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanCullingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"

// The map's light goes in steps, so a shadow may fall this share of its way beside the exact one
static constexpr float SunStepShare = 0.01f;

// Texels come out from half as wide as asked for on
static constexpr float LeastTexelShare = 0.5f;

FPosedView LPosedDetailLibrary::MakeView(const FDrawScene& Scene)
{
    const FSceneView& From = Scene.View;
    FPosedView View;
    View.Eye = From.Eye;
    View.Planes = LRenderViewsLibrary::GetCullPlanes(From, Scene.ViewProjection);
    View.Detail = LVulkanCullingLibrary::GetDetailView(Scene, Scene.DetailError);
    if (From.bSunShadows && From.Shadows.Distance > 0.0f)
    {
        View.Sun = LShadowPagesLibrary::GetSunDirection(From, false);
        View.ShadowDistance = From.Shadows.Distance;
        View.ShadowTexel = LVulkanShadowsLibrary::GetTexelView(Scene);
        View.WidestTexel = LShadowPagesLibrary::GetTexelSize(LShadowPagesLibrary::GetLevelCount(From.Shadows.Distance) - 1);
        View.CasterTexels = LVulkanShadowsLibrary::GetCasterTexels(Scene);
    }
    for (const TArray<uint32>* const Ids : {&Scene.Outline.Selected, &Scene.Outline.Hovered})
    {
        for (const uint32 Id : *Ids)
        {
            View.Outlined.Add(Id);
        }
    }
    return View;
}

float LPosedDetailLibrary::GetNeededError(const FPosedView& View, const FVector& Center, float Radius, bool bCastsShadow)
{
    const FVector Place = Center - View.Eye;
    float Needed = Touches(View.Planes, Place, Radius, FVector::Zero()) ? View.Detail.GetAllowedError(Place, Radius) : LMathLibrary::MaxFloat;
    if (!bCastsShadow || View.ShadowDistance <= 0.0f)
    {
        return Needed;
    }

    // Its shadow falls somewhere along the light behind it, no farther than shadows reach. The nearest place that it can fall on
    // needs the finest texels
    const float Reach = View.ShadowDistance + Place.Length();
    const float Wide = Radius + Reach * SunStepShare;
    const FVector Nearest = Place + View.Sun * LMathLibrary::Clamp(-FVector::DotProduct(Place, View.Sun), 0.0f, Reach);
    if (Nearest.Length() - Wide > View.ShadowDistance || !Touches(View.Planes, Place, Wide, View.Sun * Reach))
    {
        return Needed;
    }
    const float Texel = LMathLibrary::Min(LeastTexelShare * View.ShadowTexel.GetAllowedError(Nearest, Wide), View.WidestTexel);
    return LMathLibrary::Min(Needed, View.CasterTexels * Texel);
}

bool LPosedDetailLibrary::Touches(const TStaticArray<FPlane, 6>& Planes, const FVector& Center, float Radius, const FVector& Way)
{
    for (const FPlane& Plane : Planes)
    {
        if (LMathLibrary::Max(Plane.GetDistance(Center), Plane.GetDistance(Center + Way)) < -Radius)
        {
            return false;
        }
    }
    return true;
}
