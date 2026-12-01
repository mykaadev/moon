#pragma once

#include "CoreMinimal.h"
#include "World/MBehaviour.h"

// A behaviour that there is one of, which other code finds by its type: a score keeper, a spawn
// director, a save system. A world subsystem lives as long as its world; a session subsystem
// lives across the whole session, through every world the program makes, such as when Play
// stops or another scene opens. Both run each step, as every behaviour does
class MSubsystem : public MBehaviour
{
};

// A key unique to each subsystem type: the address of a constant that each type has its own of
template <typename SubsystemType>
inline constexpr char SubsystemTypeKey = 0;
