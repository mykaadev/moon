#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationOutput.h"
#include "Animation/AnimationSets/Types/EAnimationArt.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// What can lie on a level of an animation graph
enum class EAnimationLevel : uint8
{
    Graph,  // nodes that give a sequence, joined at their pins
    States, // the states of a machine, joined by arrows
};

// A node of an animation graph. Each struct that derives from it is one more type of node to pick
struct MSTRUCT(Kind, DisplayName("Animation Node")) FAnimationNode : public FGraphValue
{
public: // Functions
    /** Says in Out what the node gives. It runs once in each step in which something needs it */
    virtual void Run([[maybe_unused]] class MAnimationRun& Run, [[maybe_unused]] FAnimationOutput& Out) const {}

    /** The level that it can lie on */
    [[nodiscard]] virtual EAnimationLevel GetLevel() const { return EAnimationLevel::Graph; }

    /** The level that lies in it; not set for a node that does not open */
    [[nodiscard]] virtual TOptional<EAnimationLevel> GetInside() const { return {}; }

    /** The characters that it works on */
    [[nodiscard]] virtual EAnimationArt GetArt() const { return EAnimationArt::Any; }

    /** The name that Use Result finds it by; empty for a node without one */
    [[nodiscard]] virtual FStringView GetName() const { return {}; }

    /** Adds to Out the names of the values of the graph that it looks at. An empty one stands for none */
    virtual void AddValueNames([[maybe_unused]] TArray<FString>& Out) const {}

    /** Adds to Out the names of the sequences of the set that it plays. An empty one stands for none */
    virtual void AddSequenceNames([[maybe_unused]] TArray<FString>& Out) const {}

    /** Adds to Out the names of the bones and sockets of the model that it needs. An empty one stands for none */
    virtual void AddBoneNames([[maybe_unused]] TArray<FString>& Out) const {}

public: // Variables
    /** The type of the pins that a sequence passes through */
    static constexpr FName PinType = FName("Animation");
};
