#include "Rocks/MRock.h"

#include "Physics2D/Components/Physics2DComponents.h"
#include "Run/Library/FMiningRules.h"
#include "Run/MMiningRun.h"

void MRock::OnSetup()
{
    Run = GetWorld().FindSubsystem<MMiningRun>();
}

float MRock::GetRadius() const
{
    const FCollider2DComponent* const Collider = GetEntity().FindComponent<FCollider2DComponent>();
    return Collider != nullptr ? Collider->Radius : 0.0f;
}

void MRock::OnFixedUpdate(float)
{
    if (Run == nullptr || !Run->IsActive())
    {
        return;
    }
    const float Radius = GetRadius();
    FBody2DComponent& Body = GetEntity().EditComponent<FBody2DComponent>();
    FVector2 Position = FMiningRules::GetPosition(GetEntity());

    // Rocks turn back before they reach the base, so the way home stays open
    const float ClearDistance = Run->GetSettings().BaseRadius + Radius + 150.0f;
    const bool bTowardBase = FVector2::DotProduct(Body.Velocity, Position) < 0.0f;
    if (Position.LengthSquared() < ClearDistance * ClearDistance && bTowardBase)
    {
        const FVector2 Outward = Position.GetSafeNormal();
        Body.Velocity -= Outward * (2.0f * FVector2::DotProduct(Body.Velocity, Outward));
    }

    // The walls stop only the ship; a rock turns back at the edge by this rule
    const float Limit = Run->GetSettings().WorldHalfSize - Radius;
    bool bMoved = false;
    if (FMath::Abs(Position.X) > Limit)
    {
        Position.X = FMath::Clamp(Position.X, -Limit, Limit);
        Body.Velocity.X = -Body.Velocity.X;
        bMoved = true;
    }
    if (FMath::Abs(Position.Y) > Limit)
    {
        Position.Y = FMath::Clamp(Position.Y, -Limit, Limit);
        Body.Velocity.Y = -Body.Velocity.Y;
        bMoved = true;
    }
    if (bMoved)
    {
        FMiningRules::SetPosition(GetEntity(), Position);
    }
}
