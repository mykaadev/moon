#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "World/FEntityId.h"
#include "World/MWorld.h"

// A component's reference to another entity of the same world, by its lasting id, so it
// survives saving, loading and Play, where handles do not. A reflected property may hold one;
// files write the id, and the editor shows the entity's name
//
//     MPROPERTY(EditAnywhere)
//     FEntityRef Target;
//     ...
//     if (const MEntity Entity = Turret.Target.Resolve(World); Entity.IsValid()) { ... }
struct FEntityRef final
{
public: // Functions
    /** A reference to Entity, or an empty one when Entity has no id */
    [[nodiscard]] static FEntityRef To(MEntity Entity) { return FEntityRef{Entity.IsValid() ? Entity.GetId() : FEntityId()}; }

    /** The entity in World, or an invalid handle when it is empty or the entity is gone */
    [[nodiscard]] MEntity Resolve(class MWorld& World) const { return Id.IsValid() ? World.FindById(Id) : MEntity(); }

    /** False for an empty reference */
    [[nodiscard]] constexpr bool IsSet() const { return Id.IsValid(); }

    [[nodiscard]] constexpr bool operator==(const FEntityRef& Other) const = default;

public: // Variables
    /** The id of the entity */
    FEntityId Id{};
};

// An entity reference is a value that reflected properties may hold; files hold the id's text,
// or "" for an empty reference
template <>
struct TPropertyType<FEntityRef>
{
    static constexpr EPropertyType Type = EPropertyType::EntityRef;

    /** The id's text, or "" */
    [[nodiscard]] static FString ToText(const FEntityRef& Value) { return Value.IsSet() ? Value.Id.ToString() : FString(); }

    /** The reference from its text, or nothing */
    [[nodiscard]] static TOptional<FEntityRef> FromText(FStringView Text)
    {
        if (Text.IsEmpty())
        {
            return FEntityRef{};
        }
        const TOptional<FEntityId> Id = FEntityId::Parse(Text);
        return Id.IsSet() ? TOptional<FEntityRef>(FEntityRef{Id.GetValue()}) : TOptional<FEntityRef>();
    }
};
