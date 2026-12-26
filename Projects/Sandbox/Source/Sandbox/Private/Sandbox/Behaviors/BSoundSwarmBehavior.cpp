#include "Sandbox/Behaviors/BSoundSwarmBehavior.h"

#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Sandbox/Behaviors/BStressGridBehavior.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BSoundSwarmBehavior::OnFixedUpdate(float)
{
    SSoundPlayerSubsystem* const Sounds = GetWorld().FindSubsystem<SSoundPlayerSubsystem>();
    const BStressGridBehavior* const Grid = FindBehavior<BStressGridBehavior>();
    const TArrayView<const FEntity> Copies = Grid ? Grid->GetCopies() : TArrayView<const FEntity>();
    if (Sounds == nullptr || Copies.IsEmpty())
    {
        return;
    }

    // The loops start once, on the first step with copies; the short sounds start at copies in turn
    if (LoopHandles.IsEmpty() && Loops > 0 && LoopSound.Sound.IsSet())
    {
        for (int32 Loop = 0; Loop < Loops; ++Loop)
        {
            Sounds->SetLooping(LoopHandles.Emplace(), LoopSound, true);
        }
    }
    if (!ShotSound.Sound.IsSet())
    {
        return;
    }
    for (int32 Shot = 0; Shot < Shots; ++Shot)
    {
        const FEntity Copy = Copies[BStressGridBehavior::NextCopy(ShotCursor, Copies.Num())];
        if (const CTransformComponent* const Transform = Copy.FindComponent<CTransformComponent>())
        {
            Sounds->Play(ShotSound, FVector2(Transform->Local.Location.X, Transform->Local.Location.Y));
        }
    }
}

void BSoundSwarmBehavior::OnDisable()
{
    if (SSoundPlayerSubsystem* const Sounds = GetWorld().FindSubsystem<SSoundPlayerSubsystem>())
    {
        for (FSoundHandle& Handle : LoopHandles)
        {
            Sounds->SetLooping(Handle, LoopSound, false);
        }
    }
    LoopHandles.Clear();
}
