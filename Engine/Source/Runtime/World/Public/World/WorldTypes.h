#pragma once

#include "CoreMinimal.h"

// When in a step a behavior runs. The groups run in this order
enum class ETickGroup : uint8
{
    PrePhysics,  // Controls, movement, gameplay rules
    Physics,     // The physics simulation, which moves the bodies and finds their contacts
    PostPhysics, // Work that needs where things ended up, such as collisions and scores
    Late,        // After the world transforms are up to date, such as cameras
};

// What a world is for, which decides the registered subsystems it runs
enum class EWorldKind : uint8
{
    Game, // a world that plays and takes steps
    Edit, // a tool's world that a person edits: it runs only the subsystems made for the editor, between edits
};
