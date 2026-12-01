#pragma once

#include "CoreMinimal.h"
#include "Misc/Guid.h"

// The lasting identity of an authored entity: an entity placed in a scene keeps it through
// saving, loading, undo and Play, and files and references name the entity by it. Entities
// that gameplay makes at run time have none
//
//     const FEntityId Id = FEntityId::New();
//     Rock.SetId(Id);
//     FEntity Found = World.FindById(Id);
struct FEntityId final
{
public: // Functions
    /** A new, unique id */
    [[nodiscard]] static FEntityId New() { return FEntityId{FGuid::NewGuid()}; }

    /** The id from its text, such as "ea3b9f24-4ea5-42b4-83fe-a34c820cba11", or nothing */
    [[nodiscard]] static TOptional<FEntityId> Parse(FStringView Text)
    {
        const TOptional<FGuid> Guid = FGuid::Parse(Text);
        return Guid.IsSet() ? TOptional<FEntityId>(FEntityId{Guid.GetValue()}) : TOptional<FEntityId>();
    }

    /** The id as text */
    [[nodiscard]] FString ToString() const { return Guid.ToString(); }

    /** False for the empty id, which no entity has */
    [[nodiscard]] constexpr bool IsValid() const { return Guid.IsValid(); }

    [[nodiscard]] constexpr bool operator==(const FEntityId& Other) const = default;

public: // Variables
    /** The GUID */
    FGuid Guid{};
};
