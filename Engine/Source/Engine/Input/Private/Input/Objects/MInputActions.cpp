#include "Input/Objects/MInputActions.h"

#include "Input/Libraries/LInputActionFileLibrary.h"

TResult<void> MInputActions::AddSet(const FInputActionSet& Set)
{
    // Checked first, so a failed set changes nothing
    for (const FInputContextDesc& ContextDesc : Set.Contexts)
    {
        if (FindContext(ContextDesc.Name) != nullptr)
        {
            return MakeError("A context named '{}' already exists.", ContextDesc.Name);
        }
        for (const FInputActionDesc& ActionDesc : ContextDesc.Actions)
        {
            const FInputActionId Existing = FindAction(ActionDesc.Name);
            if (Existing.IsValid() && Actions[Existing.Index].Type != ActionDesc.Type)
            {
                const FStringView ExistingType = LInputActionFileLibrary::GetTypeName(Actions[Existing.Index].Type);
                return MakeError("The action '{}' is already {}, not {}.", ActionDesc.Name, ExistingType,
                    LInputActionFileLibrary::GetTypeName(ActionDesc.Type));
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
    Driven.Clear();
    Events.Clear();
}

FInputActionId MInputActions::FindAction(FStringView Name) const
{
    for (int32 Index = 0; Index < Actions.Num(); ++Index)
    {
        if (Actions[Index].Name.Equals(Name, ECaseSensitivity::Insensitive))
        {
            return FInputActionId(Index);
        }
    }
    return {};
}

bool MInputActions::ActivateContext(FStringView Name)
{
    FContext* const Context = FindContext(Name);
    if (Context == nullptr)
    {
        return false;
    }
    if (!Context->bActive)
    {
        Context->bActive = true;
        Context->ActivationNumber = NextActivationNumber++;

        // What its inputs did before it went off is over, so nothing counts as released or held since then
        for (FMapping& Mapping : Context->Mappings)
        {
            for (FBindingState& State : Mapping.Bindings)
            {
                State.bWasDown = false;
                State.DownSeconds = 0.0f;
            }
        }
    }
    return true;
}

void MInputActions::DeactivateContext(FStringView Name)
{
    if (FContext* const Context = FindContext(Name))
    {
        Context->bActive = false;
    }
}

bool MInputActions::IsContextActive(FStringView Name) const
{
    const FContext* const Context = FindContext(Name);
    return Context != nullptr && Context->bActive;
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

    // An input that a consuming mapping read is hidden from the contexts read after it
    TArray<FConsumedInput> Consumed;
    for (FContext* const Context : GetReadOrder())
    {
        for (FMapping& Mapping : Context->Mappings)
        {
            FAction& Action = Actions[Mapping.Action];
            for (FBindingState& State : Mapping.Bindings)
            {
                const FInputSource Source = State.Binding.Input;
                const FConsumedInput* const Blocker = Consumed.FindByPredicate([Source](const FConsumedInput& Input)
                {
                    return Input.Source.Overlaps(Source);
                });
                const bool bPressed = !Source.IsMotion()
                    && Current.Read(Source).Length() >= PressThreshold && Previous.Read(Source).Length() < PressThreshold;
                if (Blocker != nullptr && bPressed)
                {
                    FInputActionEvent Event;
                    Event.Action = Action.Name;
                    Event.Change = EInputActionChange::Blocked;
                    Event.Input = Source.GetName();
                    Event.BlockedBy = Blocker->Context;
                    Events.Add(MoveTemp(Event));
                }

                // A consumed input reads as released, so its binding stops firing
                const FVector2 Raw = Blocker == nullptr ? ReadBinding(State.Binding, Current) : FVector2::Zero();
                UpdateBinding(State, Action, Raw, Previous, DeltaTime);
            }
        }

        // Only now, so the actions of one context can share an input
        for (const FMapping& Mapping : Context->Mappings)
        {
            if (!Mapping.bConsume)
            {
                continue;
            }
            // An input consumed twice keeps its first context, the one found first above
            for (const FBindingState& State : Mapping.Bindings)
            {
                FConsumedInput Taken;
                Taken.Source = State.Binding.Input;
                Taken.Context = Context->Name;
                Consumed.Add(Taken);
            }
        }
    }

    ApplyDriven(DeltaTime);
    for (FAction& Action : Actions)
    {
        FinishAction(Action);
    }
}

void MInputActions::ApplyDriven(float DeltaTime)
{
    for (const FDrive& Drive : Driven)
    {
        const bool bOn = Contexts.ContainsByPredicate([&Drive](const FContext& Context)
        {
            return Context.bActive && Context.Mappings.ContainsByPredicate([&Drive](const FMapping& Mapping) { return Mapping.Action == Drive.Action.Index; });
        });
        if (!bOn || Drive.Value == FVector2::Zero())
        {
            continue;
        }
        FAction& Action = Actions[Drive.Action.Index];
        const bool bDelta = Action.Type == EInputValueType::Delta1D || Action.Type == EInputValueType::Delta2D;
        Action.FiredBy = Action.bActive ? Action.FiredBy : FInputSource();
        Action.bActive = true;
        Action.Value += bDelta ? Drive.Value * DeltaTime : Drive.Value;
    }
    Driven.Clear();
}

bool MInputActions::Reads(const TFunction<bool(FInputSource)>& Matches) const
{
    for (const FContext& Context : Contexts)
    {
        for (const FMapping& Mapping : Context.Mappings)
        {
            if (Context.bActive && Mapping.Bindings.ContainsByPredicate([&Matches](const FBindingState& State) { return Matches(State.Binding.Input); }))
            {
                return true;
            }
        }
    }
    return false;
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
        Infos.Add(FInputContextInfo(Context.Name, Context.Priority, Context.Description, Context.bActive));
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
        FInputActionInfo Info;
        Info.Name = Action.Name;
        Info.Type = Action.Type;
        Info.Value = Action.Value;
        Info.bActive = Action.bActive;
        Info.bInActiveContext = false;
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
                    const FInputBinding& Binding = State.Binding;
                    const FString Name = FString::Format("{}: {}", Context.Name, Binding.Input.GetName());
                    Info.Bindings.Add(Binding.Trigger == EInputTrigger::Held
                            ? Name
                            : FString::Format("{} ({})", Name, LInputActionFileLibrary::GetTriggerName(Binding.Trigger)));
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
    FVector2 Value = Devices.Read(Binding.Input);
    if (Binding.DeadZone <= 0.0f)
    {
        return Value;
    }

    // What is left beyond the dead zone is spread over the whole range, so the value still reaches 1
    const float Range = 1.0f - Binding.DeadZone;
    if (Binding.Input.Is2D())
    {
        const float Length = Value.Length();
        const float Scaled = LMathLibrary::Min((Length - Binding.DeadZone) / Range, 1.0f);
        return Length <= Binding.DeadZone ? FVector2::Zero() : Value * (Scaled / Length);
    }
    const float Magnitude = LMathLibrary::Abs(Value.X);
    const float Sign = Value.X > 0.0f ? 1.0f : -1.0f;
    return FVector2(Magnitude <= Binding.DeadZone ? 0.0f : Sign * (Magnitude - Binding.DeadZone) / Range, 0.0f);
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
    ENGINE_CHECKF(Id.Index >= 0 && Id.Index < Actions.Num(),
        "The input action id {} is not valid. Check FindAction's result.", Id.Index);
    return Actions[Id.Index];
}

MInputActions::FContext* MInputActions::FindContext(FStringView Name)
{
    return const_cast<FContext*>(static_cast<const MInputActions*>(this)->FindContext(Name));
}

const MInputActions::FContext* MInputActions::FindContext(FStringView Name) const
{
    return Contexts.FindByPredicate([Name](const FContext& Context)
    {
        return Context.Name.Equals(Name, ECaseSensitivity::Insensitive);
    });
}

TArray<MInputActions::FContext*> MInputActions::GetReadOrder()
{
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
        if (Left->Priority != Right->Priority)
        {
            return Left->Priority > Right->Priority;
        }
        return Left->ActivationNumber > Right->ActivationNumber;
    });
    return Order;
}

void MInputActions::UpdateBinding(FBindingState& State, FAction& Action, FVector2 Raw, const FInputDeviceState& Previous, float DeltaTime)
{
    const FInputBinding& Binding = State.Binding;
    const bool bDown = Raw.Length() >= PressThreshold;
    State.DownSeconds = bDown ? State.DownSeconds + DeltaTime : 0.0f;

    // A value follows a stick or a trigger from the end of its dead zone
    const bool bFollows = Binding.Input.IsAnalog() && Action.Type != EInputValueType::Bool;

    // The devices tell a press: a binding that was off or hidden did not see that its input was already down
    bool bFires = false;
    switch (Binding.Trigger)
    {
    case EInputTrigger::Held:     bFires = bFollows ? Raw != FVector2::Zero() : bDown; break;
    case EInputTrigger::Pressed:  bFires = bDown && ReadBinding(Binding, Previous).Length() < PressThreshold; break;
    case EInputTrigger::Released: bFires = !bDown && State.bWasDown; break;
    case EInputTrigger::Hold:     bFires = bDown && State.DownSeconds >= Binding.HoldSeconds; break;
    case EInputTrigger::Count:    break;
    }
    State.bWasDown = bDown;
    if (!bFires)
    {
        return;
    }

    // An analog input that is held gives its value; a key, a press or a release counts as 1
    const bool bHeld = Binding.Trigger == EInputTrigger::Held || Binding.Trigger == EInputTrigger::Hold;
    FVector2 Contribution = Raw;
    if (!Binding.Input.Is2D())
    {
        const bool bAnalogValue = Binding.Input.IsAnalog() && bHeld;
        const float Amount = bAnalogValue ? Raw.X : 1.0f;
        Contribution = Binding.Axis == EInputAxis::Y ? FVector2(0.0f, Amount) : FVector2(Amount, 0.0f);
    }
    Contribution *= Binding.Scale;

    // What the mouse did is already an amount for this frame
    const bool bDelta = Action.Type == EInputValueType::Delta1D || Action.Type == EInputValueType::Delta2D;
    if (bDelta && bHeld && !Binding.Input.IsMotion())
    {
        Contribution *= DeltaTime;
    }
    if (!Action.bActive)
    {
        Action.FiredBy = Binding.Input;
    }
    Action.bActive = true;
    Action.Value += Binding.bNegate ? -Contribution : Contribution;
}

void MInputActions::FinishAction(FAction& Action)
{
    switch (Action.Type)
    {
    case EInputValueType::Bool:
        Action.Value = Action.bActive ? FVector2(1.0f, 0.0f) : FVector2::Zero();
        break;
    case EInputValueType::Axis1D:
        // Two opposite keys at once cancel out
        Action.Value = FVector2(LMathLibrary::Clamp(Action.Value.X, -1.0f, 1.0f), 0.0f);
        Action.bActive = Action.Value.X != 0.0f;
        break;
    case EInputValueType::Axis2D:
        if (Action.Value.LengthSquared() > 1.0f)
        {
            Action.Value = Action.Value.GetSafeNormal();
        }
        Action.bActive = Action.Value.LengthSquared() > 0.0f;
        break;
    case EInputValueType::Delta1D:
        Action.Value.Y = 0.0f;
        Action.bActive = Action.Value.X != 0.0f;
        break;
    case EInputValueType::Delta2D:
        Action.bActive = Action.Value != FVector2::Zero();
        break;
    case EInputValueType::Count:
        break;
    }

    // The mouse starts and stops many times in a second, which is nothing to tell
    const bool bWasTold = Action.bTold;
    Action.bTold = Action.bActive && !Action.FiredBy.IsMotion();
    if (Action.bTold && !bWasTold)
    {
        FInputActionEvent Event;
        Event.Action = Action.Name;
        Event.Change = EInputActionChange::Started;
        Event.Input = Action.FiredBy.IsValid() ? Action.FiredBy.GetName() : FString("Screen");
        Events.Add(MoveTemp(Event));
    }
    else if (!Action.bTold && bWasTold)
    {
        FInputActionEvent Event;
        Event.Action = Action.Name;
        Event.Change = EInputActionChange::Ended;
        Events.Add(MoveTemp(Event));
    }
}
