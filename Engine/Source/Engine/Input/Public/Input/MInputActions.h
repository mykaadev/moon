#pragma once

#include "CoreMinimal.h"
#include "Input/Data/FInputActionSet.h"
#include "Input/Data/FInputDeviceState.h"
#include "Input/FInputSource.h"
#include "Input/InputTypes.h"

// Actions from .input files, evaluated each frame from the input devices. Gameplay code reads
// actions, never keys, so players and designers can rebind them in data:
//
//     Move = Input.FindAction("Move");               // once, such as in OnStart
//     Input.ActivateContext("Flight");
//     const FVector2 Direction = Input.GetAxis2D(Move);
//
// Active contexts read their bindings from the highest priority down; an action that
// consumes hides its inputs from lower contexts
class MInputActions final
{
public: // Functions
    /** The length at which an input counts as down, for what only starts or ends with it, such as a jump on a trigger */
    static constexpr float PressThreshold = 0.5f;

    /** No actions */
    MInputActions() = default;

    MInputActions(const MInputActions&) = delete;
    MInputActions& operator=(const MInputActions&) = delete;

    /** Adds the contexts and actions of Set. Fails when a context name is taken, or an action already exists with
     *  another type */
    TResult<void> AddSet(const FInputActionSet& Set);

    /** Removes every context and action. Ids found before become invalid */
    void Clear();

    /** The action named Name, compared without regard to case; an invalid id when there is none */
    [[nodiscard]] FInputActionId FindAction(FStringView Name) const;

    /** Turns the context Name on. Returns false when there is no such context */
    bool ActivateContext(FStringView Name);

    /** Turns the context Name off */
    void DeactivateContext(FStringView Name);

    /** True while the context Name is on */
    [[nodiscard]] bool IsContextActive(FStringView Name) const;

    /** Evaluates every action from the device states of this frame and the last one. DeltaTime is the real time between
     *  them, in seconds */
    void Update(const FInputDeviceState& Current, const FInputDeviceState& Previous, float DeltaTime);

    /** True while the action fires */
    [[nodiscard]] bool IsActive(FInputActionId Action) const;

    /** True in the frame the action starts firing */
    [[nodiscard]] bool WasPressed(FInputActionId Action) const;

    /** True in the frame the action stops firing */
    [[nodiscard]] bool WasReleased(FInputActionId Action) const;

    /** The value of a one-axis action: from -1 to 1 for Axis1D, how much to change by in this frame for Delta1D, 1 or 0
     *  for a bool action */
    [[nodiscard]] float GetAxis(FInputActionId Action) const;

    /** The value of a 2D action: X is right, Y is forward or up. No longer than 1 for Axis2D; how much to change by in
     *  this frame for Delta2D */
    [[nodiscard]] FVector2 GetAxis2D(FInputActionId Action) const;

    /** Every context, highest priority first */
    [[nodiscard]] TArray<FInputContextInfo> GetContexts() const;

    /** Every action, sorted by name */
    [[nodiscard]] TArray<FInputActionInfo> GetActions() const;

    /** What happened to the actions in the last update */
    [[nodiscard]] const TArray<FInputActionEvent>& GetEvents() const { return Events; }

    /** The bindings of Action in every context, in the contexts' order */
    [[nodiscard]] TArray<FInputBinding> GetBindings(FInputActionId Action) const;

private:
    /** The state of one binding of one context */
    struct FBindingState final
    {
        /** What the binding is */
        FInputBinding Binding;

        /** True when its input was down in the last update */
        bool bWasDown = false;

        /** How long its input has been down, in seconds */
        float DownSeconds = 0.0f;
    };

    /** An action as one context maps it */
    struct FMapping final
    {
        /** The action's index */
        int32 Action = IndexNone;

        /** True when it hides its inputs from lower contexts */
        bool bConsume = false;

        /** Its bindings in this context */
        TArray<FBindingState> Bindings;
    };

    /** A context */
    struct FContext final
    {
        /** What it is */
        FString Name;

        /** Its priority */
        int32 Priority = 0;

        /** When it is active, for people */
        FString Description;

        /** True while it is active */
        bool bActive = false;

        /** When it was activated, so that of two contexts with the same priority the newer reads first */
        uint64 ActivationNumber = 0;

        /** The actions it maps */
        TArray<FMapping> Mappings;
    };

    /** An input that a consuming mapping read, hidden from the contexts read after it */
    struct FConsumedInput final
    {
        /** The input */
        FInputSource Source;

        /** The name of the context that consumed it */
        FString Context;
    };

    /** An action and its value */
    struct FAction final
    {
        /** The name */
        FString Name;

        /** The type of value */
        EInputValueType Type = EInputValueType::Bool;

        /** The value in this frame */
        FVector2 Value;

        /** True while it fires */
        bool bActive = false;

        /** True when it fired in the last frame */
        bool bWasActive = false;

        /** True while an event told that it started, and none yet that it ended */
        bool bTold = false;

        /** The input that made it fire first in this frame, for events */
        FInputSource FiredBy;
    };

    /** The value of Binding's input after its dead zone, before Negate and Axis */
    [[nodiscard]] static FVector2 ReadBinding(const FInputBinding& Binding, const FInputDeviceState& Devices);

    /** The checked action of Id */
    [[nodiscard]] const FAction& GetAction(FInputActionId Id) const;

    /** The context named Name, compared without regard to case, or null */
    [[nodiscard]] FContext* FindContext(FStringView Name);

    /** The context named Name, compared without regard to case, or null */
    [[nodiscard]] const FContext* FindContext(FStringView Name) const;

    /** The active contexts in the order they read their bindings: highest priority first, and of two with the same
     *  priority the newer */
    [[nodiscard]] TArray<FContext*> GetReadOrder();

    /** Advances the binding State by one frame with its input's value Raw, and adds what it fires to Action */
    static void UpdateBinding(FBindingState& State, FAction& Action, FVector2 Raw, float DeltaTime);

    /** Limits Action's summed value to its type's range and records when it started or ended */
    void FinishAction(FAction& Action);

private: // Variables
    /** The contexts */
    TArray<FContext> Contexts;

    /** The actions */
    TArray<FAction> Actions;

    /** The number the next activated context gets */
    uint64 NextActivationNumber = 1;

    /** What happened in the last update */
    TArray<FInputActionEvent> Events;
};
