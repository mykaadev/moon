#pragma once

#include "CoreMinimal.h"

class MBehaviour;
class MEntity;
class MSession;
class MSubsystem;
class MWorld;

// When in a step a behaviour runs. The groups run in this order
enum class ETickGroup : uint8
{
    PrePhysics,  // Controls, movement, gameplay rules
    Physics,     // The physics simulation, which moves the bodies and finds their contacts
    PostPhysics, // Work that needs where things ended up, such as collisions and scores
    Late,        // After the world transforms are up to date, such as cameras
};
