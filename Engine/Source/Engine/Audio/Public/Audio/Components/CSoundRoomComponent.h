#pragma once

#include "Audio/Effects/Types/FSoundEffect.h"
#include "Core/CoreMinimal.h"

// A box in which the author says how it rings
struct MSTRUCT(DisplayName("Sound Room"), Tooltip("A box in which sounds ring as you say, instead of as its walls say. Give it a Muffle to make water of it")) CSoundRoomComponent final
{
    /** How large it is around the entity; a 2D scene only looks at its sides on the plane */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector Size = FVector(1000.0f, 1000.0f, 400.0f);

    /** How far around it the change takes */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"), Tooltip("Over this distance outside of the box it becomes what is around it"))
    float Fade = 200.0f;

    /** How it rings */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), ClampMax(20), Units("s"), Tooltip("How long it rings: 0.5 is a room, 2 a hall, 6 a cathedral"))
    float Decay = 1.5f;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1), Tooltip("How loud it rings"))
    float Amount = 0.3f;

    MPROPERTY(EditAnywhere, ClampMin(0.05f), ClampMax(1), Tooltip("How much of that time high tones ring: 1 is tiles, 0.3 is carpet"))
    float Brightness = 0.5f;

    /** What the sounds of the Effects bus go through while the listener is in it */
    MPROPERTY(EditAnywhere, Tooltip("What the sounds of the Effects bus go through while the listener is in the box, such as a Muffle under water"))
    TArray<TAnyOf<FSoundEffect>> Effects;
};
