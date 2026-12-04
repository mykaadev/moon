#pragma once

#include "CoreMinimal.h"
#include "World/MSubsystem.h"
#include "World/MWorld.h"

// The delivery job of a world, as a subsystem: it counts the cargo in the world and the cargo
// already brought into a delivery bay, and times the job from the first step until every piece
// is delivered. Delivery bays report what goes into them
//
//     MCargoDelivery& Delivery = World.AddSubsystem<MCargoDelivery>(ETickGroup::PostPhysics);
//     ... Delivery.GetDeliveredCount(), Delivery.GetCargoCount(), Delivery.IsComplete() ...
class MCargoDelivery final : public MSubsystem
{
public: // Functions
    /** Counts the cargo, and moves the clock on until every piece is delivered */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Marks Cargo as delivered when it is cargo and was not delivered yet. True when it was newly delivered */
    bool Deliver(MEntity Cargo);

    /** Adds Bay to the delivery bays, which the HUD points to */
    void AddBay(MEntity Bay);

    /** Pieces of cargo in the world, as counted at the last step */
    [[nodiscard]] int32 GetCargoCount() const { return CargoCount; }

    /** Pieces of cargo delivered, as counted at the last step and since */
    [[nodiscard]] int32 GetDeliveredCount() const { return DeliveredCount; }

    /** True once there is cargo and all of it is delivered */
    [[nodiscard]] bool IsComplete() const { return CargoCount > 0 && DeliveredCount >= CargoCount; }

    /** Seconds since the job began, stopped when it was completed */
    [[nodiscard]] float GetElapsedTime() const { return ElapsedTime; }

    /** Seconds since the last piece was delivered; very large before the first */
    [[nodiscard]] float GetTimeSinceDelivery() const { return TimeSinceDelivery; }

    /** The delivery bays that still live */
    [[nodiscard]] TArray<MEntity> GetBays() const;

private: // Variables
    /** The delivery bays */
    TArray<MEntity> Bays;

    /** Pieces of cargo in the world */
    int32 CargoCount = 0;

    /** Pieces of cargo delivered */
    int32 DeliveredCount = 0;

    /** Seconds since the job began */
    float ElapsedTime = 0.0f;

    /** Seconds since the last piece was delivered */
    float TimeSinceDelivery = 1.0e9f;
};
