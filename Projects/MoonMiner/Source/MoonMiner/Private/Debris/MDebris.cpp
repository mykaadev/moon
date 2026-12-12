#include "Debris/MDebris.h"

#include "Audio/MSoundPlayer.h"
#include "Components/Data/Components.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Run/Library/FMiningRules.h"
#include "Run/MMiningRun.h"

void MDebris::OnSetup()
{
    Run = GetWorld().FindSubsystem<MMiningRun>();
    Sounds = GetWorld().FindSubsystem<MSoundPlayer>();
    FBody2DEvents& Events = GetEntity().FindOrAddComponent<FBody2DEvents>();
    Events.OnTouchBegin.Add(this, &MDebris::OnTouchBegin);
    Events.OnTouchEnd.Add(this, &MDebris::OnTouchEnd);
}

void MDebris::OnFixedUpdate(float)
{
    if (Run == nullptr || !Run->IsActive())
    {
        return;
    }
    if (bTouchingShip)
    {
        Hit();
    }

    FVector2 Position = FMiningRules::GetPosition(GetEntity());
    bool bWrapped = false;
    if (FMath::Abs(Position.X) > Run->GetSettings().WorldHalfSize)
    {
        Position.X -= 2.0f * Run->GetSettings().WorldHalfSize * (Position.X > 0.0f ? 1.0f : -1.0f);
        bWrapped = true;
    }
    if (FMath::Abs(Position.Y) > Run->GetSettings().WorldHalfSize)
    {
        Position.Y -= 2.0f * Run->GetSettings().WorldHalfSize * (Position.Y > 0.0f ? 1.0f : -1.0f);
        bWrapped = true;
    }

    // A wrapped piece jumps; blending across the world would draw it in between
    if (bWrapped)
    {
        FMiningRules::SetPosition(GetEntity(), Position);
        GetEntity().EditComponent<FTransformComponent>().bTeleport = true;
    }
}

void MDebris::OnTouchBegin(const FTouch2D& Touch)
{
    if (Run != nullptr && Run->IsActive() && Touch.Other == Run->GetState().Ship)
    {
        bTouchingShip = true;
        Hit();
    }
}

void MDebris::OnTouchEnd(MEntity Other)
{
    if (Run != nullptr && Other == Run->GetState().Ship)
    {
        bTouchingShip = false;
    }
}

void MDebris::Hit()
{
    if (Run->HitShip(GetEntity()) && Sounds != nullptr)
    {
        Sounds->Play(HitSound);
    }
}
