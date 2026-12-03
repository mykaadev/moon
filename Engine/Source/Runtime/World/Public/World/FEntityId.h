#pragma once

#include "CoreMinimal.h"
#include "Misc/FGuid.h"

// The lasting identity of an authored entity: an entity placed in a scene keeps it through
// saving, loading, undo and Play, and files and references name the entity by it. Entities
// that gameplay makes at run time have none
//
//     const FEntityId Id = FEntityId::New();
//     Rock.SetId(Id);
//     MEntity Found = World.FindById(Id);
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

    /**
     * The id of the entity at Path inside the instance whose root has the id Root: always the
     * same for the same root and path, so an instance's entities keep their ids each time a
     * scene opens, and references to them hold
     */
    [[nodiscard]] static constexpr FEntityId Derive(FEntityId Root, FStringView Path)
    {
        // Two 64-bit FNV-1a hashes of the root's id and the path, with different starts
        uint64 First = 0xcbf29ce484222325ull;
        uint64 Second = 0x84222325cbf29ce4ull;
        const auto Mix = [&First, &Second](uint8 Byte)
        {
            First = (First ^ Byte) * 0x100000001b3ull;
            Second = (Second ^ Byte) * 0x100000001b3ull + 0x9e3779b97f4a7c15ull;
        };
        for (const uint32 Part : {Root.Guid.A, Root.Guid.B, Root.Guid.C, Root.Guid.D})
        {
            for (int32 Shift = 0; Shift < 32; Shift += 8)
            {
                Mix(static_cast<uint8>(Part >> Shift));
            }
        }
        for (int32 Index = 0; Index < Path.Len(); ++Index)
        {
            Mix(static_cast<uint8>(Path[Index]));
        }
        FEntityId Derived;
        Derived.Guid.A = static_cast<uint32>(First >> 32);
        Derived.Guid.B = static_cast<uint32>(First) | 1u;
        Derived.Guid.C = static_cast<uint32>(Second >> 32);
        Derived.Guid.D = static_cast<uint32>(Second);
        return Derived;
    }

    /** The id as text */
    [[nodiscard]] FString ToString() const { return Guid.ToString(); }

    /** False for the empty id, which no entity has */
    [[nodiscard]] constexpr bool IsValid() const { return Guid.IsValid(); }

    [[nodiscard]] constexpr bool operator==(const FEntityId& Other) const = default;

    /** A hash of the id, for hashed containers */
    [[nodiscard]] constexpr uint64 GetTypeHash() const { return Guid.GetTypeHash(); }

public: // Variables
    /** The GUID */
    FGuid Guid{};
};
