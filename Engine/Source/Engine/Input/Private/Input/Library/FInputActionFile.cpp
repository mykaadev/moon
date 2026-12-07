#include "Input/Library/FInputActionFile.h"

#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Input/FInputSource.h"
#include "Toml/FTomlNode.h"

/** The value type names as files write them, in the order of EInputValueType */
static constexpr FStringView TypeNames[] = {"Bool", "Axis1D", "Axis2D"};

/** The trigger names as files write them, in the order of EInputTrigger */
static constexpr FStringView TriggerNames[] = {"Held", "Pressed", "Released", "Hold"};

TResult<FInputActionSet> FInputActionFile::Load(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, EAssetType::InputActions);
    if (SourcePath.IsError())
    {
        return SourcePath.GetError();
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(SourcePath.GetValue());
    if (Text.IsError())
    {
        return Text.GetError();
    }
    return Parse(Text.GetValue(), SourcePath.GetValue());
}

TResult<FInputActionSet> FInputActionFile::Parse(FStringView Text, FStringView FileName)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, FileName);
    if (Root.IsError())
    {
        return Root.GetError();
    }
    const FTomlNode Contexts = (*Root)["Contexts"];
    if (!Contexts.IsTable())
    {
        return MakeError("'{}' has no contexts. Add one, such as [Contexts.Gameplay].", FileName);
    }

    FInputActionSet Set;
    TMap<FString, EInputValueType> Types;
    for (const FString& Name : Contexts.GetKeys())
    {
        TResult<FInputContextDesc> Context =
            ReadContext(Contexts[Name], Name, FString::Format("{}: Contexts.{}", FileName, Name), Types);
        if (Context.IsError())
        {
            return Context.GetError();
        }
        Set.Contexts.Add(Context.StealValue());
    }
    return Set;
}

FStringView FInputActionFile::GetTypeName(EInputValueType Type)
{
    return TypeNames[static_cast<int32>(Type)];
}

FStringView FInputActionFile::GetTriggerName(EInputTrigger Trigger)
{
    return TriggerNames[static_cast<int32>(Trigger)];
}

TResult<FInputContextDesc> FInputActionFile::ReadContext(
    const FTomlNode& Table, FStringView Name, const FString& Path, TMap<FString, EInputValueType>& Types)
{
    if (!Table.IsTable())
    {
        return MakeError("{} is not a table.", Path);
    }
    static constexpr FStringView Keys[] = {"Priority", "Description", "Actions"};
    if (const TOptional<FString> Unknown = FindUnknownKey(Table, Keys))
    {
        return MakeError("{} has the unknown key '{}'. Contexts take Priority, Description and Actions.", Path, *Unknown);
    }

    FInputContextDesc Context;
    Context.Name = FString(Name);
    Context.Priority = static_cast<int32>(Table["Priority"].GetInteger().Get(0));
    Context.Description = Table["Description"].GetString().Get(FString());
    const FTomlNode Actions = Table["Actions"];
    for (const FString& ActionName : Actions.GetKeys())
    {
        const FString ActionPath = FString::Format("{}.Actions.{}", Path, ActionName);
        TResult<FInputActionDesc> Action = ReadAction(Actions[ActionName], ActionName, ActionPath);
        if (Action.IsError())
        {
            return Action.GetError();
        }

        // An action that two contexts map is one action, so its type must agree
        if (const EInputValueType* const Known = Types.Find(ActionName); Known != nullptr && *Known != Action->Type)
        {
            return MakeError("{} is {}, but another context maps {} as {}. An action has one type.", ActionPath,
                GetTypeName(Action->Type), ActionName, GetTypeName(*Known));
        }
        Types.Add(ActionName, Action->Type);
        Context.Actions.Add(Action.StealValue());
    }
    return Context;
}

TResult<FInputActionDesc> FInputActionFile::ReadAction(const FTomlNode& Table, FStringView Name, const FString& Path)
{
    if (!Table.IsTable())
    {
        return MakeError("{} is not a table.", Path);
    }
    static constexpr FStringView Keys[] = {"Type", "Consume", "Description", "Bindings"};
    if (const TOptional<FString> Unknown = FindUnknownKey(Table, Keys))
    {
        return MakeError("{} has the unknown key '{}'. Actions take Type, Consume, Description and Bindings.", Path, *Unknown);
    }

    FInputActionDesc Action;
    Action.Name = FString(Name);
    const FString Type = Table["Type"].GetString().Get(FString("Bool"));
    const int32 TypeIndex = FindName(TypeNames, Type);
    if (TypeIndex == IndexNone)
    {
        return MakeError("{}: '{}' is not an action type. Use Bool, Axis1D or Axis2D.", Path, Type);
    }
    Action.Type = static_cast<EInputValueType>(TypeIndex);
    Action.bConsume = Table["Consume"].GetBool().Get(false);
    Action.Description = Table["Description"].GetString().Get(FString());

    for (const FTomlNode& Binding : Table["Bindings"].GetItems())
    {
        if (!Binding.IsTable())
        {
            return MakeError("{}: each binding is a table, such as {{ Input = \"Keyboard.W\" }}.", Path);
        }
        TResult<FInputBinding> Read = ReadBinding(Binding, Path, Action.Type);
        if (Read.IsError())
        {
            return Read.GetError();
        }
        Action.Bindings.Add(Read.StealValue());
    }
    return Action;
}

TResult<FInputBinding> FInputActionFile::ReadBinding(const FTomlNode& Table, const FString& Path, EInputValueType ActionType)
{
    static constexpr FStringView Keys[] = {"Input", "Trigger", "HoldSeconds", "Negate", "Axis", "DeadZone"};
    if (const TOptional<FString> Unknown = FindUnknownKey(Table, Keys))
    {
        return MakeError(
            "{} has a binding with the unknown key '{}'. Bindings take Input, Trigger, HoldSeconds, Negate, Axis and DeadZone.", Path,
            *Unknown);
    }

    FInputBinding Binding;
    const TOptional<FString> InputName = Table["Input"].GetString();
    if (!InputName)
    {
        return MakeError("{} has a binding without Input, such as Input = \"Keyboard.W\".", Path);
    }
    const TOptional<FInputSource> Source = FInputSource::FromName(*InputName);
    if (!Source)
    {
        return MakeError(
            "{}: '{}' is not an input. Write Keyboard.<Key>, Mouse.<Button> or Gamepad.<Input>, such as Gamepad.South.", Path,
            *InputName);
    }
    Binding.Source = *Source;
    if (Binding.Source.Is2D() && ActionType == EInputValueType::Axis1D)
    {
        return MakeError("{}: {} has two axes. A one-axis action takes one of them, such as Gamepad.LeftStickX.", Path, *InputName);
    }

    const FString Trigger = Table["Trigger"].GetString().Get(FString("Held"));
    const int32 TriggerIndex = FindName(TriggerNames, Trigger);
    if (TriggerIndex == IndexNone)
    {
        return MakeError("{}: '{}' is not a trigger. Use Held, Pressed, Released or Hold.", Path, Trigger);
    }
    Binding.Trigger = static_cast<EInputTrigger>(TriggerIndex);
    Binding.HoldSeconds = static_cast<float>(Table["HoldSeconds"].GetNumber().Get(0.0));
    if (Binding.Trigger == EInputTrigger::Hold && Binding.HoldSeconds <= 0.0f)
    {
        return MakeError("{}: the Hold trigger of {} needs HoldSeconds above 0, such as HoldSeconds = 0.2.", Path, *InputName);
    }

    Binding.bNegate = Table["Negate"].GetBool().Get(false);
    const FString Axis = Table["Axis"].GetString().Get(FString("X"));
    if (Axis != "X" && Axis != "Y")
    {
        return MakeError("{}: Axis is \"X\" (right) or \"Y\" (forward), not '{}'.", Path, Axis);
    }
    Binding.Axis = Axis == "Y" ? EInputAxis::Y : EInputAxis::X;
    Binding.DeadZone = static_cast<float>(Table["DeadZone"].GetNumber().Get(0.0));
    if (Binding.DeadZone < 0.0f || Binding.DeadZone >= 1.0f)
    {
        return MakeError("{}: DeadZone is from 0 to below 1, not {}.", Path, Binding.DeadZone);
    }
    return Binding;
}

TOptional<FString> FInputActionFile::FindUnknownKey(const FTomlNode& Table, TArrayView<const FStringView> Allowed)
{
    for (const FString& Key : Table.GetKeys())
    {
        bool bAllowed = false;
        for (const FStringView Name : Allowed)
        {
            bAllowed = bAllowed || Name == Key.View();
        }
        if (!bAllowed)
        {
            return Key;
        }
    }
    return {};
}

int32 FInputActionFile::FindName(TArrayView<const FStringView> Names, FStringView Name)
{
    for (int32 Index = 0; Index < Names.Num(); ++Index)
    {
        if (Names[Index].Equals(Name, ECaseSensitivity::Insensitive))
        {
            return Index;
        }
    }
    return IndexNone;
}
