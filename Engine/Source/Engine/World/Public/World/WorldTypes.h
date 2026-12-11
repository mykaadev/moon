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

// Where a registered subsystem lives
enum class ESubsystemScope : uint8
{
    World,   // each world makes its own, and it lives as long as the world
    Session, // the session makes one when it starts, and it lives through every world
};

// When in a program's frame a session subsystem with a phase runs: with real time, whether or not a
// world runs. The phases run in this order
enum class EFramePhase : uint8
{
    BeginFrame,   // before the game and the world update, such as the input's actions
    AfterWorld,   // after the game and the world updated, such as the sound output
    BeforeRender, // before the frame is drawn, such as caches that reload changed assets
};
