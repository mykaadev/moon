#pragma once

#include "Blueprints/Data/FAnimationOutput.h"
#include "Graphs/GraphKindTypes.h"
#include "Reflection/TAnyOf.h"

// What can lie on a level of an animation blueprint
enum class EAnimationLevel : uint8
{
    Graph,  // nodes that give a sequence, joined at their pins
    States, // the states of a machine, joined by arrows
};

// A node of an animation blueprint. Each struct that derives from it is one more type of node to pick
struct MSTRUCT(Kind, DisplayName("Animation Node")) FAnimationNode : public FGraphValue
{
public: // Functions
    /** Says in Out what the node gives. It runs once in each step in which something needs it */
    virtual void Run([[maybe_unused]] class MAnimationRun& Run, [[maybe_unused]] FAnimationOutput& Out) const {}

    /** The level that it can lie on */
    [[nodiscard]] virtual EAnimationLevel GetLevel() const { return EAnimationLevel::Graph; }

    /** The level that lies in it; not set for a node that does not open */
    [[nodiscard]] virtual TOptional<EAnimationLevel> GetInside() const { return {}; }

    /** Adds to Out the names of the values of the blueprint that it looks at. An empty one stands for none */
    virtual void AddValueNames([[maybe_unused]] TArray<FString>& Out) const {}

public: // Variables
    /** The type of the pins that a sequence passes through */
    static constexpr FName PinType = FName("Animation");
};
