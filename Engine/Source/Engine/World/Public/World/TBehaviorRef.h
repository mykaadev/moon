#pragma once

#include "CoreMinimal.h"
#include "World/FEntityRef.h"
#include "World/MBehavior.h"

// A reference to the behavior of BehaviorType on an entity of the same world, kept by the
// entity's lasting id
//
//     MPROPERTY(EditAnywhere)
//     TBehaviorRef<MLauncher> Launcher;
//     ...
//     if (MLauncher* Found = Launcher.Resolve(GetWorld())) { ... }
template <typename BehaviorType>
struct TBehaviorRef final
{
public: // Functions
    /** A reference to the behavior of BehaviorType on Entity, or an empty one when Entity has no id */
    [[nodiscard]] static TBehaviorRef To(MEntity InEntity)
    {
        TBehaviorRef Reference;
        Reference.Entity = FEntityRef::To(InEntity);
        return Reference;
    }

    /** The first behavior of BehaviorType on the entity in World; null when the reference is empty, the entity is gone, or it has none */
    [[nodiscard]] BehaviorType* Resolve(MWorld& World) const
    {
        MBehavior* const Known = Serial != 0 ? World.FindBehavior(Serial) : nullptr;
        if (BehaviorType* const Typed = dynamic_cast<BehaviorType*>(Known); Typed != nullptr && Known->GetEntity().GetId() == Entity.Id)
        {
            return Typed;
        }
        const MEntity Found = Entity.Resolve(World);
        BehaviorType* const Behavior = Found.IsValid() ? Found.FindBehavior<BehaviorType>() : nullptr;
        Serial = Behavior != nullptr ? Behavior->GetSerial() : 0;
        return Behavior;
    }

    /** False for an empty reference */
    [[nodiscard]] constexpr bool IsSet() const { return Entity.IsSet(); }

    [[nodiscard]] constexpr bool operator==(const TBehaviorRef& Other) const { return Entity == Other.Entity; }

public: // Variables
    /** The entity; first, so tools can read the reference as an entity reference */
    FEntityRef Entity;

    /** The serial number of the behavior last found, to find it again quickly; 0 for none */
    mutable uint64 Serial = 0;
};

// A behavior reference is saved as its entity's id
template <typename BehaviorType>
struct TPropertyType<TBehaviorRef<BehaviorType>>
{
    static_assert(TIsStandardLayout<TBehaviorRef<BehaviorType>>, "Tools read a behavior reference as the entity reference it starts with.");

    static constexpr EPropertyType Type = EPropertyType::EntityRef;

    /** The entity's id, or "" */
    [[nodiscard]] static FString ToText(const TBehaviorRef<BehaviorType>& Value) { return TPropertyType<FEntityRef>::ToText(Value.Entity); }

    /** The reference from its text, or nothing */
    [[nodiscard]] static TOptional<TBehaviorRef<BehaviorType>> FromText(FStringView Text)
    {
        const TOptional<FEntityRef> Entity = TPropertyType<FEntityRef>::FromText(Text);
        if (!Entity.IsSet())
        {
            return {};
        }
        TBehaviorRef<BehaviorType> Reference;
        Reference.Entity = Entity.GetValue();
        return Reference;
    }

    /** The behavior type the entity must have */
    [[nodiscard]] static const FStructInfo& GetRequiredType() { return FReflection::GetStruct<BehaviorType>(); }
};
