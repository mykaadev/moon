#include "Playground/Round/Subsystems/SRoundSubsystem.h"

#include "World/Registries/MComponentRegistry.h"

void SRoundSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PostPhysics;
    Types.RegisterSubsystem<SRoundSubsystem>(Type);
}

void SRoundSubsystem::OnFixedUpdate(MWorld& /*World*/, float FixedDeltaTime)
{
    Time += bFinished ? 0.0f : FixedDeltaTime;
}

bool SRoundSubsystem::Finish()
{
    if (bFinished || !HasAllCoins())
    {
        return false;
    }
    bFinished = true;
    return true;
}

void SRoundSubsystem::HideHint(FStringView Text)
{
    if (Hint == Text)
    {
        Hint = FString();
    }
}
