#include "Audio/Types/SoundActions.h"

#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "World/Graphs/Types/GraphKindTypes.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

TResult<void> FPlaySoundAction::Run(const FActionRun& Run) const
{
    MWorld* const World = Run.FindWorld();
    SSoundPlayerSubsystem* const Player = World != nullptr ? World->FindSubsystem<SSoundPlayerSubsystem>() : nullptr;
    if (Player == nullptr)
    {
        return {};
    }
    FSoundCue Cue;
    Cue.Sound = Sound;
    Cue.Volume = Volume;

    // What is about no entity, such as the flow of a level, sounds everywhere
    if (bEverywhere || (Who.IsEmpty() && !Run.Entity.IsValid()))
    {
        (void)Player->Play(Cue);
        return {};
    }
    const TResult<FTransform> Place = Run.FindPlace(Who);
    ENGINE_RETURN_IF_ERROR(Place);
    (void)Player->Play(Cue, FScenePlane::Of(*World).ToPlane(Place->Location));
    return {};
}

void FPlaySoundAction::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Music;
    Out.Hue = EUIHue::Mint;
    Out.Subject = Who;
}

FString FPlaySoundAction::FindProblem() const
{
    return Sound.IsSet() ? FString() : "has no sound to play";
}
