#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// A delivery bay: on an entity whose Collider 3D is a sensor, such as the floor of a hangar, it
// delivers each piece of cargo that goes into it, and tints the delivered piece
class MDeliveryBay final : public MBehavior
{
public: // Functions
    /** Finds the delivery job, joins it as a bay, and listens for what goes into the sensor */
    void OnSetup() override;

private:
    /** Delivers Touch's other entity when it is cargo */
    void OnTouchBegin(const struct FTouch3D& Touch);

private: // Variables
    /** The color that a delivered piece of cargo shows, multiplied with its own */
    MPROPERTY(EditAnywhere)
    FColor DeliveredTint = FColor::FromHex(0xB8E6C2);

    /** The world's delivery job, or null in a world without one */
    class MCargoDelivery* Delivery = nullptr;
};
