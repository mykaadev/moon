#include "Playground/Round/Behaviors/BGoalBehavior.h"

#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"
#include "World/Components/CStaticMeshComponent.h"

void BGoalBehavior::OnSetup()
{
    Round = GetWorld().FindSubsystem<SRoundSubsystem>();
    GetEntity().FindOrAddComponent<FBody3DEvents>().OnTouchBegin.Add(this, &BGoalBehavior::OnTouchBegin);
}

void BGoalBehavior::OnUpdate(float /*DeltaTime*/)
{
    if (bReady || Round == nullptr || !Round->HasAllCoins())
    {
        return;
    }
    bReady = true;
    if (CStaticMeshComponent* const Mesh = GetEntity().FindComponentToEdit<CStaticMeshComponent>())
    {
        Mesh->Tint = ReadyTint;
    }
}

void BGoalBehavior::OnTouchBegin(const FTouch3D& Touch)
{
    if (Touch.Other.FindBehavior<BPlayerControlBehavior>() == nullptr || Round == nullptr || !Round->Finish())
    {
        return;
    }
    if (SSoundPlayerSubsystem* const Sounds = GetWorld().FindSubsystem<SSoundPlayerSubsystem>())
    {
        Sounds->Play(Sound);
    }
}
