#pragma once

#include "CoreMinimal.h"

// Marks an entity as cargo that counts when it is pushed into a delivery bay, such as a crate
struct MSTRUCT(DisplayName("Cargo")) FCargoComponent final
{
    /** True once the cargo reached a delivery bay; never saved */
    MPROPERTY(VisibleAnywhere, Transient)
    bool bDelivered = false;
};
