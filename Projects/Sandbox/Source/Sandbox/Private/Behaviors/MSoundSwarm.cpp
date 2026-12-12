#include "Behaviors/MSoundSwarm.h"

#include "Audio/MSoundPlayer.h"
#include "Behaviors/MStressGrid.h"
#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MSoundSwarm::OnFixedUpdate(float)
{
    MSoundPlayer* const Sounds = GetWorld().FindSubsystem<MSoundPlayer>();
    const MStressGrid* const Grid = FindBehavior<MStressGrid>();
    const TArrayView<const MEntity> Copies = Grid ? Grid->GetCopies() : TArrayView<const MEntity>();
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
        const MEntity Copy = Copies[MStressGrid::NextCopy(ShotCursor, Copies.Num())];
        if (const FTransformComponent* const Transform = Copy.FindComponent<FTransformComponent>())
        {
            Sounds->Play(ShotSound, FVector2{Transform->Local.Location.X, Transform->Local.Location.Y});
        }
    }
}

void MSoundSwarm::OnDisable()
{
    if (MSoundPlayer* const Sounds = GetWorld().FindSubsystem<MSoundPlayer>())
    {
        for (FSoundHandle& Handle : LoopHandles)
        {
            Sounds->SetLooping(Handle, LoopSound, false);
        }
    }
    LoopHandles.Clear();
}
