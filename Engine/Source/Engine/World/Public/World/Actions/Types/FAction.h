#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Actions/Types/FActionRun.h"

// Something that happens at once, such as a sound that plays. Each struct that derives from it is one more type that people can pick: in the
// steps of a flow, at a moment of an animation, and in each TAnyOf<FAction> of your own, such as what an item does when it is used.
// What takes time is no action: that is a step of a flow
struct MSTRUCT(Kind, DisplayName("Action")) FAction
{
    FAction() = default;
    FAction(const FAction&) = default;
    FAction& operator=(const FAction&) = default;
    virtual ~FAction() = default;

    /** Does it. The error says in words for a person why it could not */
    virtual TResult<void> Run([[maybe_unused]] const FActionRun& Run) const { return {}; }

    /** Makes the world as it is after the action, for a flow that is loaded or skips it. Nothing for what leaves nothing behind, such as a sound */
    virtual TResult<void> Settle([[maybe_unused]] const FActionRun& Run) const { return {}; }

    /** Sets what a node with the action shows, such as its Icon, its Hue and the Subject. The pins come from the properties by themselves */
    virtual void Describe([[maybe_unused]] struct FGraphNodeDesc& Out) const {}

    /** What is wrong with its values, in words for a person; empty when all is well */
    [[nodiscard]] virtual FString FindProblem() const { return FString(); }
};
