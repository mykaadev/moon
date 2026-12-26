#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Objects/MWorld.h"

// Functions of behaviors that run when something happens, such as a touch
template <typename... ArgumentTypes>
class TBehaviorEvent final
{
public: // Functions
    /** Runs Method on Behavior each time the event fires */
    template <typename BehaviorType>
    void Add(BehaviorType* Behavior, void (BehaviorType::*Method)(ArgumentTypes...))
    {
        static_assert(TIsDerivedFrom<BehaviorType, BBehavior>, "TBehaviorEvent binds functions of behaviors.");
        FBinding Binding;
        Binding.Serial = Behavior->GetSerial();
        Binding.Call = [Method](BBehavior& Target, ArgumentTypes... Arguments)
        {
            (static_cast<BehaviorType&>(Target).*Method)(Arguments...);
        };
        Bindings.Add(MoveTemp(Binding));
    }

    /** Removes every binding of Behavior */
    void Remove(const BBehavior& Behavior)
    {
        const uint64 Serial = Behavior.GetSerial();
        Bindings.RemoveAll([Serial](const FBinding& Binding)
        { return Binding.Serial == Serial; });
    }

    /** True when nothing is bound */
    [[nodiscard]] bool IsEmpty() const { return Bindings.IsEmpty(); }

    /** Runs the bound functions of behaviors on active entities in bind order */
    void Broadcast(const MWorld& World, ArgumentTypes... Arguments) const
    {
        Bindings.RemoveAll([&World](const FBinding& Binding)
        { return World.FindBehavior(Binding.Serial) == nullptr; });
        const TArray<FBinding> Calls = Bindings;
        for (const FBinding& Binding : Calls)
        {
            BBehavior* const Behavior = World.FindBehavior(Binding.Serial);
            if (Behavior != nullptr && Behavior->IsEnabled() && Behavior->GetEntity().IsActive())
            {
                Binding.Call(*Behavior, Arguments...);
            }
        }
    }

private: // Types
    /** A function of one behavior */
    struct FBinding
    {
        /** The behavior's serial number */
        uint64 Serial = 0;

        /** Runs the function on the behavior */
        TFunction<void(BBehavior&, ArgumentTypes...)> Call;
    };

private: // Variables
    /** The bindings, in the order they were added; a broadcast drops those of gone behaviors */
    mutable TArray<FBinding> Bindings;
};
