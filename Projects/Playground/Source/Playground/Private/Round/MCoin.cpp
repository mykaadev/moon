#include "Round/MCoin.h"

#include "Audio/MSoundPlayer.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Round/MRound.h"

void MCoin::OnSetup()
{
    if (MRound* const Round = GetWorld().FindSubsystem<MRound>())
    {
        Round->AddCoin();
    }
    GetEntity().FindOrAddComponent<FBody3DEvents>().OnTouchBegin.Add(this, &MCoin::OnTouchBegin);
}

void MCoin::OnTouchBegin(const FTouch3D& Touch)
{
    // A sensor also finds the floor and other sensors, so only the layer tells who it is
    const FCollider3DComponent* const Collider = Touch.Other.FindComponent<FCollider3DComponent>();
    MRound* const Round = GetWorld().FindSubsystem<MRound>();
    if (Collider == nullptr || Collider->Layer != CollectedBy || Round == nullptr)
    {
        return;
    }
    Round->CollectCoin();
    if (MSoundPlayer* const Sounds = GetWorld().FindSubsystem<MSoundPlayer>())
    {
        Sounds->Play(Sound);
    }

    // Off at once: a cart touches it with its body and its wheels in the same step, and it counts one time
    GetEntity().SetActive(false);
    GetEntity().Destroy();
}
