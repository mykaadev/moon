#pragma once

#include "CoreMinimal.h"
#include "Input/InputActionSet.h"
#include "Input/InputDevices.h"

// Refers to an action, for reading it each frame without looking up its name
struct FInputActionId final
{
public: // Functions
    /** True when the id refers to an action */
    [[nodiscard]] bool IsValid() const { return Index != IndexNone; }

    /** Equal when both refer to the same action */
    [[nodiscard]] bool operator==(const FInputActionId& Other) const = default;

public: // Variables
    /** The action's place in the input actions, or IndexNone */
    int32 Index = IndexNone;
};

// The state of a context, for tools
struct FInputContextInfo final
{
    /** The name */
    FString Name;

    /** Its priority */
    int32 Priority = 0;

    /** When it is active, for people */
    FString Description;

    /** True while it is active */
    bool bActive = false;
};

// The state of an action in this frame, for tools
struct FInputActionInfo final
{
    /** The name */
    FString Name;

    /** The kind of value */
    EInputValueType Type = EInputValueType::Bool;

    /** The value: X for a one-axis action, 1 or 0 for a bool */
    FVector2 Value;

    /** True while the action fires */
    bool bActive = false;

    /** True while a context that maps the action is active, so the action can fire */
    bool bInActiveContext = false;

    /** Its bindings, as "Context: Input (Trigger)", for people */
    TArray<FString> Bindings;
};

// What happened to an action
enum class EInputActionChange : uint8
{
    Started, // The action began to fire
    Ended,   // The action stopped firing
    Blocked, // A context of higher priority consumed an input that would fire it
};

// Something that happened to an action in this frame, for tools
struct FInputActionEvent final
{
    /** The action */
    FString Action;

    /** What happened */
    EInputActionChange Change = EInputActionChange::Started;

    /** The input that started the action or was consumed, such as "Keyboard.W"; empty when the action ended */
    FString Input{};

    /** The context that consumed the input, when the change is Blocked */
    FString BlockedBy{};
};

// Actions from .input files, evaluated each frame from the input devices. Gameplay code reads
// actions, never keys, so players and designers can rebind them in data:
//
//     Move = Input.FindAction("Move");               // once, such as in OnStart
//     Input.ActivateContext("Flight");
//     const FVector2 Direction = Input.GetAxis2D(Move);
//
// Active contexts read their bindings from the highest priority down; an action that
// consumes hides its inputs from lower contexts
//
// Owner of:   the contexts and actions, which contexts are active, the state of each action and binding
// Writes:     AddSet, Clear, ActivateContext, DeactivateContext, Update
// Reads:      FindAction, IsActive, WasPressed, WasReleased, GetAxis, GetAxis2D, GetContexts, GetActions, GetEvents
// Events:     none; read the state each frame
// Uses:       Core
// Saved:      nothing
class MInputActions final
{
public: // Functions
    /** No actions */
    MInputActions() = default;

    MInputActions(const MInputActions&) = delete;
    MInputActions& operator=(const MInputActions&) = delete;

    /** Adds the contexts and actions of Set. Fails when a context name is taken, or an action already exists with another type */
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

    /** Evaluates every action from the device states of this frame and the last one. DeltaTime is the real time between them, in seconds */
    void Update(const FInputDeviceState& Current, const FInputDeviceState& Previous, float DeltaTime);

    /** True while the action fires */
    [[nodiscard]] bool IsActive(FInputActionId Action) const;

    /** True in the frame the action starts firing */
    [[nodiscard]] bool WasPressed(FInputActionId Action) const;

    /** True in the frame the action stops firing */
    [[nodiscard]] bool WasReleased(FInputActionId Action) const;

    /** The value of a one-axis action, from -1 to 1; 1 or 0 for a bool action */
    [[nodiscard]] float GetAxis(FInputActionId Action) const;

    /** The value of a 2D action, no longer than 1; X is right, Y is forward */
    [[nodiscard]] FVector2 GetAxis2D(FInputActionId Action) const;

    /** Every context, highest priority first */
    [[nodiscard]] TArray<FInputContextInfo> GetContexts() const;

    /** Every action, sorted by name */
    [[nodiscard]] TArray<FInputActionInfo> GetActions() const;

    /** What happened to the actions in the last update */
    [[nodiscard]] const TArray<FInputActionEvent>& GetEvents() const { return Events; }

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

    /** An action and its value */
    struct FAction final
    {
        /** The name */
        FString Name;

        /** The kind of value */
        EInputValueType Type = EInputValueType::Bool;

        /** The value in this frame */
        FVector2 Value;

        /** True while it fires */
        bool bActive = false;

        /** True when it fired in the last frame */
        bool bWasActive = false;

        /** The input that made it fire first in this frame, for events */
        FInputSource FiredBy;
    };

    /** The value of Binding's input after its dead zone, before Negate and Axis */
    [[nodiscard]] static FVector2 ReadBinding(const FInputBinding& Binding, const FInputDeviceState& Devices);

    /** The checked action of Id */
    [[nodiscard]] const FAction& GetAction(FInputActionId Id) const;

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
