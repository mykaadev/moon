#include "Delivery/MCargoDelivery.h"

#include "Delivery/Components/FCargoComponent.h"

void MCargoDelivery::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    // Cargo can come and go, such as crates dropped by a stress test, so it is counted again each step
    int32 Cargo = 0;
    int32 Delivered = 0;
    World.Each<FCargoComponent>([&Cargo, &Delivered](MEntity, const FCargoComponent& Piece)
        {
        ++Cargo;
        Delivered += Piece.bDelivered ? 1 : 0; });
    CargoCount = Cargo;
    DeliveredCount = Delivered;
    if (!IsComplete())
    {
        ElapsedTime += FixedDeltaTime;
    }
    TimeSinceDelivery += FixedDeltaTime;
}

bool MCargoDelivery::Deliver(MEntity Cargo)
{
    FCargoComponent* const Piece = Cargo.IsValid() ? Cargo.Find<FCargoComponent>() : nullptr;
    if (Piece == nullptr || Piece->bDelivered)
    {
        return false;
    }
    Piece->bDelivered = true;
    ++DeliveredCount;
    TimeSinceDelivery = 0.0f;
    return true;
}

void MCargoDelivery::AddBay(MEntity Bay)
{
    if (Bay.IsValid() && !Bays.Contains(Bay))
    {
        Bays.Add(Bay);
    }
}

TArray<MEntity> MCargoDelivery::GetBays() const
{
    TArray<MEntity> Living;
    for (const MEntity Bay : Bays)
    {
        if (Bay.IsValid())
        {
            Living.Add(Bay);
        }
    }
    return Living;
}
