#include "Atmosphere/Libraries/LWindShapesLibrary.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Debug/Libraries/LDebugLinesLibrary.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"

// How far one arrow is from the next, and how long the arrow of the fastest air is, as shares of the radius
static constexpr float ArrowSpacing = 0.5f;
static constexpr float LongestArrow = 0.45f;

// How wide the lines of the arrows are, in pixels
static constexpr float ArrowThickness = 2.0f;

void LWindShapesLibrary::RegisterCategory(MDebugCategoryRegistry& Categories)
{
    Categories.Register(FDebugCategory(FName::FromRuntime(Category), "Wind Sources", "Wind", LRenderViewsLibrary::WindSourceColor));
}

void LWindShapesLibrary::AddSource(TArray<FDebugShape>& Out, const FRenderWindSource& Source)
{
    static constexpr FColor Color = LRenderViewsLibrary::WindSourceColor;
    LDebugLinesLibrary::AddSphere(Out, Color, Source.Place, FQuat::Identity(), Source.Radius);

    // The arrows ask the wind itself, so they are right for every kind of flow
    const float LengthPerSpeed = LongestArrow * Source.Radius / Source.Speed;
    for (int32 X = -1; X <= 1; ++X)
    {
        for (int32 Y = -1; Y <= 1; ++Y)
        {
            for (int32 Z = -1; Z <= 1; ++Z)
            {
                const FVector Step = FVector(static_cast<float>(X), static_cast<float>(Y), static_cast<float>(Z));
                const FVector Middle = Source.Place + Step * (ArrowSpacing * Source.Radius);
                const FVector Half = LWindFieldLibrary::GetSourceVelocity(Source, Middle) * (0.5f * LengthPerSpeed);
                LDebugLinesLibrary::AddArrow(Out, Color, Middle - Half, Middle + Half, ArrowThickness);
            }
        }
    }
}
