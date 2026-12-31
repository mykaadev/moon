#include "Particles/Types/EffectActions.h"

#include "Particles/Subsystems/SEffectsSubsystem.h"
#include "World/Graphs/Types/GraphKindTypes.h"
#include "World/Objects/MWorld.h"

TResult<void> FPlayEffectAction::Run(const FActionRun& Run) const
{
    TResult<FTransform> Place = Run.FindPlace(Who, Offset);
    ENGINE_RETURN_IF_ERROR(Place);
    SEffectsSubsystem* const Effects = Run.FindEntity(Who).GetWorld()->FindSubsystem<SEffectsSubsystem>();
    if (Effects != nullptr && Effect.IsValid())
    {
        Place->Scale = FVector::One() * Scale;
        (void)Effects->Play(Effect, *Place);
    }
    return {};
}

void FPlayEffectAction::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Star;
    Out.Hue = EUIHue::Orange;
    Out.Subject = Who;
}

FString FPlayEffectAction::FindProblem() const
{
    return Effect.IsValid() ? FString() : "has no effect to play";
}
