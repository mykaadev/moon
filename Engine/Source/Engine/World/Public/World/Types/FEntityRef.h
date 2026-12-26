#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FEntityId.h"

// A component's reference to another entity of the same world by its lasting id
struct FEntityRef final
{
public: // Functions
    /** A reference to Entity, or an empty one when Entity has no id */
    [[nodiscard]] static FEntityRef To(FEntity Entity) { return FEntityRef(Entity.IsValid() ? Entity.GetId() : FEntityId()); }

    /** The entity in World, or an invalid handle when it is empty or the entity is gone */
    [[nodiscard]] FEntity Resolve(class MWorld& World) const { return Id.IsValid() ? World.FindById(Id) : FEntity(); }

    /** False for an empty reference */
    [[nodiscard]] constexpr bool IsSet() const { return Id.IsValid(); }

    [[nodiscard]] constexpr bool operator==(const FEntityRef& Other) const = default;

public: // Variables
    /** The id of the entity */
    FEntityId Id;
};

// An entity reference is a value reflected properties may hold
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
            return FEntityRef();
        }
        const TOptional<FEntityId> Id = FEntityId::Parse(Text);
        return Id.IsSet() ? TOptional<FEntityRef>(FEntityRef(Id.GetValue())) : TOptional<FEntityRef>();
    }
};
