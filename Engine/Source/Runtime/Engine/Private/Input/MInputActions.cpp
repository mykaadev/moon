#include "Input/MInputActions.h"
#include "Input/Library/FInputActionFile.h"
#include "Input/FInputSource.h"
#include "Input/Data/FInputDeviceState.h"

TResult<void> MInputActions::AddSet(const FInputActionSet& Set)
{
    // Checked first, so a failed set changes nothing
    for (const FInputContextDesc& ContextDesc : Set.Contexts)
    {
        const bool bTaken = Contexts.ContainsByPredicate([&ContextDesc](const FContext& Context)
        {
            return Context.Name.Equals(ContextDesc.Name, ECaseSensitivity::Insensitive);
        });
        if (bTaken)
        {
            return MakeError("A context named '{}' already exists.", ContextDesc.Name);
        }
        for (const FInputActionDesc& ActionDesc : ContextDesc.Actions)
        {
            const FInputActionId Existing = FindAction(ActionDesc.Name);
            if (Existing.IsValid() && Actions[Existing.Index].Type != ActionDesc.Type)
            {
                return MakeError("The action '{}' is already {}, not {}.", ActionDesc.Name, FInputActionFile::GetTypeName(Actions[Existing.Index].Type), FInputActionFile::GetTypeName(ActionDesc.Type));
            }
        }
    }

    for (const FInputContextDesc& ContextDesc : Set.Contexts)
    {
        FContext Context;
        Context.Name = ContextDesc.Name;
        Context.Priority = ContextDesc.Priority;
        Context.Description = ContextDesc.Description;
        for (const FInputActionDesc& ActionDesc : ContextDesc.Actions)
        {
            FInputActionId Id = FindAction(ActionDesc.Name);
            if (!Id.IsValid())
            {
                Id.Index = Actions.Num();
                FAction NewAction;
                NewAction.Name = ActionDesc.Name;
                NewAction.Type = ActionDesc.Type;
                Actions.Add(MoveTemp(NewAction));
            }
            FMapping Mapping;
            Mapping.Action = Id.Index;
            Mapping.bConsume = ActionDesc.bConsume;
            for (const FInputBinding& Binding : ActionDesc.Bindings)
            {
                FBindingState State;
                State.Binding = Binding;
                Mapping.Bindings.Add(MoveTemp(State));
            }
            Context.Mappings.Add(MoveTemp(Mapping));
        }
        Contexts.Add(MoveTemp(Context));
    }
    return {};
}

void MInputActions::Clear()
{
    Contexts.Clear();
    Actions.Clear();
    Events.Clear();
}

FInputActionId MInputActions::FindAction(FStringView Name) const
{
    for (int32 Index = 0; Index < Actions.Num(); ++Index)
    {
        if (Actions[Index].Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return {Index};
        }
    }
    return {};
}

bool MInputActions::ActivateContext(FStringView Name)
{
    for (FContext& Context : Contexts)
    {
        if (Context.Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            if (!Context.bActive)
            {
                Context.bActive = true;
                Context.ActivationNumber = NextActivationNumber++;
            }
            return true;
        }
    }
    return false;
}

void MInputActions::DeactivateContext(FStringView Name)
{
    for (FContext& Context : Contexts)
    {
        if (Context.Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            Context.bActive = false;
        }
    }
}

bool MInputActions::IsContextActive(FStringView Name) const
{
    return Contexts.ContainsByPredicate([Name](const FContext& Context)
    {
        return Context.bActive && Context.Name.Equals(Name, ECaseSensitivity::Insensitive);
    });
}

void MInputActions::Update(const FInputDeviceState& Current, const FInputDeviceState& Previous, float DeltaTime)
{
    Events.Clear();
    for (FAction& Action : Actions)
    {
        Action.bWasActive = Action.bActive;
        Action.bActive = false;
        Action.Value = FVector2::Zero();
    }

    // Active contexts read first by priority; of two with the same priority, the newer
    TArray<FContext*> Order;
    for (FContext& Context : Contexts)
    {
        if (Context.bActive)
        {
            Order.Add(&Context);
        }
    }
    Order.Sort([](const FContext* Left, const FContext* Right)
    {
        return Left->Priority != Right->Priority ? Left->Priority > Right->Priority : Left->ActivationNumber > Right->ActivationNumber;
    });

    TArray<FInputSource> ConsumedSources;
    TArray<FString> ConsumedBy;
    for (FContext* const Context : Order)
    {
        for (FMapping& Mapping : Context->Mappings)
        {
            FAction& Action = Actions[Mapping.Action];
            for (FBindingState& State : Mapping.Bindings)
            {
                const FInputBinding& Binding = State.Binding;
                const int32 Consumed = ConsumedSources.IndexOfByPredicate([&Binding](const FInputSource& Source)
                {
                    return Source == Binding.Source;
                });
                if (Consumed != IndexNone && Current.Read(Binding.Source).Length() >= 0.5f && Previous.Read(Binding.Source).Length() < 0.5f)
                {
                    Events.Add({.Action = Action.Name, .Change = EInputActionChange::Blocked, .Input = Binding.Source.GetName(), .BlockedBy = ConsumedBy[Consumed]});
                }

                // A consumed input reads as released, so its binding stops firing
                const FVector2 Raw = Consumed == IndexNone ? ReadBinding(Binding, Current) : FVector2::Zero();
                const bool bDown = Raw.Length() >= 0.5f;
                State.DownSeconds = bDown ? State.DownSeconds + DeltaTime : 0.0f;
                bool bFires = false;
                switch (Binding.Trigger)
                {
                case EInputTrigger::Held:     bFires = bDown; break;
                case EInputTrigger::Pressed:  bFires = bDown && !State.bWasDown; break;
                case EInputTrigger::Released: bFires = !bDown && State.bWasDown; break;
                case EInputTrigger::Hold:     bFires = bDown && State.DownSeconds >= Binding.HoldSeconds; break;
                }
                State.bWasDown = bDown;
                if (!bFires)
                {
                    continue;
                }

                // An analog input that is held gives its value; a key, a press or a release counts as 1
                FVector2 Contribution;
                if (Binding.Source.Is2D())
                {
                    Contribution = Raw;
                }
                else
                {
                    const bool bAnalogValue = Binding.Source.IsAnalog() && (Binding.Trigger == EInputTrigger::Held || Binding.Trigger == EInputTrigger::Hold);
                    const float Amount = bAnalogValue ? Raw.X : 1.0f;
                    Contribution = Binding.Axis == EInputAxis::Y ? FVector2{0.0f, Amount} : FVector2{Amount, 0.0f};
                }
                if (Binding.bNegate)
                {
                    Contribution = -Contribution;
                }
                if (!Action.bActive)
                {
                    Action.FiredBy = Binding.Source;
                }
                Action.bActive = true;
                Action.Value += Contribution;
            }

            if (Mapping.bConsume)
            {
                for (const FBindingState& State : Mapping.Bindings)
                {
                    if (!ConsumedSources.Contains(State.Binding.Source))
                    {
                        ConsumedSources.Add(State.Binding.Source);
                        ConsumedBy.Add(Context->Name);
                    }
                }
            }
        }
    }

    for (FAction& Action : Actions)
    {
        switch (Action.Type)
        {
        case EInputValueType::Bool:
            Action.Value = Action.bActive ? FVector2{1.0f, 0.0f} : FVector2::Zero();
            break;
        case EInputValueType::Axis1D:
            // Two opposite keys at once cancel out
            Action.Value = {FMath::Clamp(Action.Value.X, -1.0f, 1.0f), 0.0f};
            Action.bActive = Action.Value.X != 0.0f;
            break;
        case EInputValueType::Axis2D:
            if (Action.Value.LengthSquared() > 1.0f)
            {
                Action.Value = Action.Value.GetSafeNormal();
            }
            Action.bActive = Action.Value.LengthSquared() > 0.0f;
            break;
        }
        if (Action.bActive && !Action.bWasActive)
        {
            Events.Add({.Action = Action.Name, .Change = EInputActionChange::Started, .Input = Action.FiredBy.GetName()});
        }
        else if (!Action.bActive && Action.bWasActive)
        {
            Events.Add({.Action = Action.Name, .Change = EInputActionChange::Ended});
        }
    }
}

bool MInputActions::IsActive(FInputActionId Action) const
{
    return GetAction(Action).bActive;
}

bool MInputActions::WasPressed(FInputActionId Action) const
{
    const FAction& State = GetAction(Action);
    return State.bActive && !State.bWasActive;
}

bool MInputActions::WasReleased(FInputActionId Action) const
{
    const FAction& State = GetAction(Action);
    return !State.bActive && State.bWasActive;
}

float MInputActions::GetAxis(FInputActionId Action) const
{
    return GetAction(Action).Value.X;
}

FVector2 MInputActions::GetAxis2D(FInputActionId Action) const
{
    return GetAction(Action).Value;
}

TArray<FInputContextInfo> MInputActions::GetContexts() const
{
    TArray<FInputContextInfo> Infos;
    for (const FContext& Context : Contexts)
    {
        Infos.Add({Context.Name, Context.Priority, Context.Description, Context.bActive});
    }
    Infos.StableSort([](const FInputContextInfo& Left, const FInputContextInfo& Right)
    {
        return Left.Priority > Right.Priority;
    });
    return Infos;
}

TArray<FInputActionInfo> MInputActions::GetActions() const
{
    TArray<FInputActionInfo> Infos;
    for (int32 Index = 0; Index < Actions.Num(); ++Index)
    {
        const FAction& Action = Actions[Index];
        FInputActionInfo Info{.Name = Action.Name, .Type = Action.Type, .Value = Action.Value, .bActive = Action.bActive, .bInActiveContext = false, .Bindings = {}};
        for (const FContext& Context : Contexts)
        {
            for (const FMapping& Mapping : Context.Mappings)
            {
                if (Mapping.Action != Index)
                {
                    continue;
                }
                Info.bInActiveContext = Info.bInActiveContext || Context.bActive;
                for (const FBindingState& State : Mapping.Bindings)
                {
                    const bool bDefaultTrigger = State.Binding.Trigger == EInputTrigger::Held;
                    Info.Bindings.Add(bDefaultTrigger ? FString::Format("{}: {}", Context.Name, State.Binding.Source.GetName())
                                                      : FString::Format("{}: {} ({})", Context.Name, State.Binding.Source.GetName(), FInputActionFile::GetTriggerName(State.Binding.Trigger)));
                }
            }
        }
        Infos.Add(MoveTemp(Info));
    }
    Infos.Sort([](const FInputActionInfo& Left, const FInputActionInfo& Right)
    {
        return Left.Name.ToLower() < Right.Name.ToLower();
    });
    return Infos;
}

FVector2 MInputActions::ReadBinding(const FInputBinding& Binding, const FInputDeviceState& Devices)
{
    FVector2 Value = Devices.Read(Binding.Source);
    if (Binding.DeadZone <= 0.0f)
    {
        return Value;
    }

    // What is left beyond the dead zone is spread over the whole range, so the value still reaches 1
    const float Range = 1.0f - Binding.DeadZone;
    if (Binding.Source.Is2D())
    {
        const float Length = Value.Length();
        return Length <= Binding.DeadZone ? FVector2::Zero() : Value * (FMath::Min((Length - Binding.DeadZone) / Range, 1.0f) / Length);
    }
    const float Magnitude = FMath::Abs(Value.X);
    return {Magnitude <= Binding.DeadZone ? 0.0f : (Value.X > 0.0f ? 1.0f : -1.0f) * (Magnitude - Binding.DeadZone) / Range, 0.0f};
}

TArray<FInputBinding> MInputActions::GetBindings(FInputActionId Action) const
{
    TArray<FInputBinding> Bindings;
    for (const FContext& Context : Contexts)
    {
        for (const FMapping& Mapping : Context.Mappings)
        {
            if (Mapping.Action != Action.Index)
            {
                continue;
            }
            for (const FBindingState& State : Mapping.Bindings)
            {
                Bindings.Add(State.Binding);
            }
        }
    }
    return Bindings;
}

const MInputActions::FAction& MInputActions::GetAction(FInputActionId Id) const
{
    ENGINE_CHECKF(Id.Index >= 0 && Id.Index < Actions.Num(), "The input action id {} is not valid. Check FindAction's result.", Id.Index);
    return Actions[Id.Index];
}
