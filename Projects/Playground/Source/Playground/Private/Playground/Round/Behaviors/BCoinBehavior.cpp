#include "Playground/Round/Behaviors/BCoinBehavior.h"

#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"

void BCoinBehavior::OnSetup()
{
    if (SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>())
    {
        Round->AddCoin();
    }
    GetEntity().FindOrAddComponent<FBody3DEvents>().OnTouchBegin.Add(this, &BCoinBehavior::OnTouchBegin);
}

void BCoinBehavior::OnTouchBegin(const FTouch3D& Touch)
{
    // A sensor also finds the floor and other sensors, so only the layer tells who it is
    const CCollider3DComponent* const Collider = Touch.Other.FindComponent<CCollider3DComponent>();
    SRoundSubsystem* const Round = GetWorld().FindSubsystem<SRoundSubsystem>();
    if (Collider == nullptr || Collider->Layer != CollectedBy || Round == nullptr)
    {
        return;
    }
    Round->CollectCoin();
    if (SSoundPlayerSubsystem* const Sounds = GetWorld().FindSubsystem<SSoundPlayerSubsystem>())
    {
        Sounds->Play(Sound);
    }

    // Off at once: a cart touches it with body and wheels in one step, and it counts once
    GetEntity().SetActive(false);
    GetEntity().Destroy();
}
