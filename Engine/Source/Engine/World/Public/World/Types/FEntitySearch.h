#pragma once

#include "World/Types/FNamedEntity.h"

// Whom something is about, such as a flow, a condition or an action, and how it finds others by name
struct FEntitySearch
{
public: // Functions
    /** The entity named Name: who plays that part, a child of Entity, or else any in the world. Entity itself for an empty name */
    [[nodiscard]] FEntity FindEntity(FStringView Name) const;

    /** The world to look in, or null */
    [[nodiscard]] class MWorld* FindWorld() const { return World != nullptr ? World : Entity.IsValid() ? Entity.GetWorld() : nullptr; }

public: // Variables
    /** Whom it is about; not valid for nobody */
    FEntity Entity;

    /** The world to look in; null for that of Entity */
    MWorld* World = nullptr;

    /** Who plays the parts that a graph names */
    TArrayView<const FNamedEntity> Roles;

    /** Whom it found by name so far, which makes the next time fast; null to look each time */
    class MKnownEntities* Known = nullptr;
};
