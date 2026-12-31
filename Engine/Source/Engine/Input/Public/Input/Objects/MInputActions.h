#pragma once

#include "Core/CoreMinimal.h"
#include "Input/Types/FInputActionSet.h"
#include "Input/Types/FInputDeviceState.h"
#include "Input/Types/FInputSource.h"
#include "Input/Types/InputTypes.h"

// Actions from .input files, evaluated each frame from the input devices
class MInputActions final
{
public: // Functions
    /** The length at which an input counts as down, for what only starts or ends with it */
    static constexpr float PressThreshold = 0.5f;

    /** No actions */
    MInputActions() = default;

    MInputActions(const MInputActions&) = delete;
    MInputActions& operator=(const MInputActions&) = delete;

    /** Adds the contexts and actions of Set; fails on a taken context name or a type clash */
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

    /** Evaluates every action from this frame's and the last frame's device states */
    void Update(const FInputDeviceState& Current, const FInputDeviceState& Previous, float DeltaTime);

    /** Adds Value to Action in the next Update, as an input that is held would, such as a button on the screen. Nothing while no context that maps the action is on */
    void Drive(FInputActionId Action, FVector2 Value) { Driven.Add(FDrive(Action, Value)); }

    /** Forgets what Drive added since the last Update */
    void ClearDriven() { Driven.Clear(); }

    /** True when a context that is on reads an input for which Matches is true */
    [[nodiscard]] bool Reads(const TFunction<bool(FInputSource)>& Matches) const;

    /** True while the action fires */
    [[nodiscard]] bool IsActive(FInputActionId Action) const;

    /** True in the frame the action starts firing */
    [[nodiscard]] bool WasPressed(FInputActionId Action) const;

    /** True in the frame the action stops firing */
    [[nodiscard]] bool WasReleased(FInputActionId Action) const;

    /** The value of a one-axis action: -1 to 1 for Axis1D, a change this frame for Delta1D */
    [[nodiscard]] float GetAxis(FInputActionId Action) const;

    /** The value of a 2D action: X right, Y forward or up; at most length 1 for Axis2D */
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

        /** True when it saw its input down in the last update */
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

    /** An action that something on the screen drives */
    struct FDrive final
    {
        /** The action */
        FInputActionId Action;

        /** What it adds */
        FVector2 Value;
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

        /** The input that made it fire first in this frame, for events; none for something on the screen */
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

    /** The active contexts in read order: highest priority first, then the newer */
    [[nodiscard]] TArray<FContext*> GetReadOrder();

    /** Advances the binding State by one frame with its input's value Raw and the devices of the last frame */
    static void UpdateBinding(FBindingState& State, FAction& Action, FVector2 Raw, const FInputDeviceState& Previous, float DeltaTime);

    /** Adds what the screen drives to the actions that an active context maps */
    void ApplyDriven(float DeltaTime);

    /** Limits Action's summed value to its type's range and records when it started or ended */
    void FinishAction(FAction& Action);

private: // Variables
    /** The contexts */
    TArray<FContext> Contexts;

    /** The actions */
    TArray<FAction> Actions;

    /** The number the next activated context gets */
    uint64 NextActivationNumber = 1;

    /** What the screen drives in the next update */
    TArray<FDrive> Driven;

    /** What happened in the last update */
    TArray<FInputActionEvent> Events;
};
