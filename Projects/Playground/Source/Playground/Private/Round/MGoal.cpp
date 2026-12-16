#include "Round/MGoal.h"

#include "Audio/MSoundPlayer.h"
#include "Characters/MPlayerControl.h"
#include "Components/Data/Components.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "Round/MRound.h"

void MGoal::OnSetup()
{
    Round = GetWorld().FindSubsystem<MRound>();
    GetEntity().FindOrAddComponent<FBody3DEvents>().OnTouchBegin.Add(this, &MGoal::OnTouchBegin);
}

void MGoal::OnUpdate(float /*DeltaTime*/)
{
    if (bReady || Round == nullptr || !Round->HasAllCoins())
    {
        return;
    }
    bReady = true;
    if (FStaticMeshComponent* const Mesh = GetEntity().FindComponentToEdit<FStaticMeshComponent>())
    {
        Mesh->Tint = ReadyTint;
    }
}

void MGoal::OnTouchBegin(const FTouch3D& Touch)
{
    if (Touch.Other.FindBehavior<MPlayerControl>() == nullptr || Round == nullptr || !Round->Finish())
    {
        return;
    }
    if (MSoundPlayer* const Sounds = GetWorld().FindSubsystem<MSoundPlayer>())
    {
        Sounds->Play(Sound);
    }
}
