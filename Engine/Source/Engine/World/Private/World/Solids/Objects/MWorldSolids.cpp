#include "World/Solids/Objects/MWorldSolids.h"

TOptional<FSolidHit> MWorldSolids::FindSolid(const FVector& From, const FVector& To) const
{
    TOptional<FSolidHit> First;
    for (const ISolids* const Each : All)
    {
        if (const TOptional<FSolidHit> Hit = Each->FindSolid(From, To); Hit.IsSet() && (!First.IsSet() || Hit->Distance < First->Distance))
        {
            First = Hit;
        }
    }
    return First;
}

TOptional<FVector> MWorldSolids::FindLastStill(const FVector& From, const FVector& To) const
{
    TOptional<FVector> Last;
    for (const ISolids* const Each : All)
    {
        if (const TOptional<FVector> Met = Each->FindLastStill(From, To);
            Met.IsSet() && (!Last.IsSet() || (*Met - From).LengthSquared() > (*Last - From).LengthSquared()))
        {
            Last = Met;
        }
    }
    return Last;
}

uint64 MWorldSolids::GetStillNumber(const FVector& Min, const FVector& Max) const
{
    uint64 Number = 0;
    for (const ISolids* const Each : All)
    {
        Number += Each->GetStillNumber(Min, Max);
    }
    return Number;
}

bool MWorldSolids::MayHaveSolid(const FVector& Min, const FVector& Max) const
{
    return All.ContainsByPredicate([&](const ISolids* Each) { return Each->MayHaveSolid(Min, Max); });
}

bool MWorldSolids::HasSolid(const FVector& Min, const FVector& Max) const
{
    return All.ContainsByPredicate([&](const ISolids* Each) { return Each->HasSolid(Min, Max); });
}

void MWorldSolids::AddBodies(MWorld& World, const FVector& Min, const FVector& Max, TArray<FSolidBody>& Out) const
{
    for (const ISolids* const Each : All)
    {
        Each->AddBodies(World, Min, Max, Out);
    }
}

TOptional<FCharacterBody> MWorldSolids::FindCharacterBody(FEntity Entity) const
{
    for (const ISolids* const Each : All)
    {
        if (const TOptional<FCharacterBody> Body = Each->FindCharacterBody(Entity); Body.IsSet())
        {
            return Body;
        }
    }
    return {};
}

FCharacterMoved MWorldSolids::MoveCharacter(const FCharacterMove& Move, float DeltaTime) const
{
    // By the physics that its body is in
    for (const ISolids* const Each : All)
    {
        if (Each->FindCharacterBody(Move.Character).IsSet())
        {
            return Each->MoveCharacter(Move, DeltaTime);
        }
    }
    return ISolids::MoveCharacter(Move, DeltaTime);
}

TOptional<float> MWorldSolids::Push(FEntity Entity, const FVector& Direction, float Speed, float MostImpulse)
{
    for (ISolids* const Each : All)
    {
        if (const TOptional<float> Before = Each->Push(Entity, Direction, Speed, MostImpulse); Before.IsSet())
        {
            return Before;
        }
    }
    return {};
}

TOptional<FLooseBody> MWorldSolids::FindLooseBody(FEntity Entity) const
{
    for (const ISolids* const Each : All)
    {
        if (const TOptional<FLooseBody> Body = Each->FindLooseBody(Entity); Body.IsSet())
        {
            return Body;
        }
    }
    return {};
}

void MWorldSolids::AddForceAt(FEntity Entity, const FVector& Force, const FVector& Point)
{
    // Each leaves out what is not its own
    for (ISolids* const Each : All)
    {
        Each->AddForceAt(Entity, Force, Point);
    }
}
