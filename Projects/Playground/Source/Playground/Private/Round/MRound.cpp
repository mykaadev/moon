#include "Round/MRound.h"

#include "Components/MComponentRegistry.h"

void MRound::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::PostPhysics;
    Types.RegisterSubsystem<MRound>(Type);
}

void MRound::OnFixedUpdate(MWorld& /*World*/, float FixedDeltaTime)
{
    Time += bFinished ? 0.0f : FixedDeltaTime;
}

bool MRound::Finish()
{
    if (bFinished || !HasAllCoins())
    {
        return false;
    }
    bFinished = true;
    return true;
}

void MRound::HideHint(FStringView Text)
{
    if (Hint == Text)
    {
        Hint = FString();
    }
}
