#include "Delivery/MCargoDelivery.h"

#include "Delivery/Components/FCargoComponent.h"
#include "Game/GameTypes.h"

void MCargoDelivery::OnFixedUpdate(MWorld& World, float FixedDeltaTime)
{
    // Cargo can come and go, such as crates dropped by a stress test, so it is counted again each step
    int32 Cargo = 0;
    int32 Delivered = 0;
    const auto Count = [&Cargo, &Delivered](MEntity, const FCargoComponent& Piece)
    {
        ++Cargo;
        Delivered += Piece.bDelivered ? 1 : 0;
    };
    World.Each<FCargoComponent>(Count);
    CargoCount = Cargo;
    DeliveredCount = Delivered;
    if (!bStarted)
    {
        bStarted = true;
        ReportStart();
    }
    if (!IsComplete())
    {
        ElapsedTime += FixedDeltaTime;
    }
    TimeSinceDelivery += FixedDeltaTime;
}

bool MCargoDelivery::Deliver(MEntity Cargo)
{
    FCargoComponent* const Piece = Cargo.IsValid() ? Cargo.FindComponentToEdit<FCargoComponent>() : nullptr;
    if (Piece == nullptr || Piece->bDelivered)
    {
        return false;
    }

    // A bay's touches of the first step are what it held from the start: stock on its shelves, not a delivery
    if (!bStarted)
    {
        Cargo.RemoveComponent<FCargoComponent>();
        ++StockCount;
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

void MCargoDelivery::ReportStart() const
{
    if (Bays.IsEmpty())
    {
        FLog::Warning(LogOutpost, "The world has no delivery bay, so no cargo can be delivered. Place the Hangar Bay "
                                  "prefab in the scene.");
    }
    if (CargoCount == 0)
    {
        FLog::Warning(LogOutpost, "The world has no cargo to deliver. Give the crates the Cargo component.");
    }
    FLog::Info(LogOutpost, "{} pieces of cargo to bring to {} delivery bays; {} already in a bay are stock.", CargoCount,
        Bays.Num(), StockCount);
}
