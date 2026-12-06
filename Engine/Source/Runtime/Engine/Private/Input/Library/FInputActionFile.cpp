#include "Input/Library/FInputActionFile.h"

#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Input/FInputSource.h"

#include <toml.hpp>

#include <optional>
#include <string>

// Reads the parts of an .input file
class FInputActionSetReader final
{
public: // Functions
    FInputActionSetReader() = delete;

    /** The first key of Table that is not in Allowed, or empty when all are allowed */
    [[nodiscard]] static TOptional<FString> FindUnknownKey(const toml::table& Table, TArrayView<const FStringView> Allowed)
    {
        for (const auto& [Key, Node] : Table)
        {
            const FStringView Name(Key.str().data(), static_cast<int32>(Key.str().size()));
            bool bKnown = false;
            for (const FStringView Candidate : Allowed)
            {
                bKnown = bKnown || Candidate == Name;
            }
            if (!bKnown)
            {
                return FString(Name);
            }
        }
        return {};
    }

    /** Reads one binding of the action at Path */
    [[nodiscard]] static TResult<FInputBinding> ReadBinding(const toml::table& Table, const FString& Path, EInputValueType ActionType)
    {
        static constexpr FStringView Keys[] = {"Input", "Trigger", "HoldSeconds", "Negate", "Axis", "DeadZone"};
        if (const TOptional<FString> Unknown = FindUnknownKey(Table, Keys))
        {
            return MakeError("{} has a binding with the unknown key '{}'. Bindings take Input, Trigger, HoldSeconds, Negate, Axis and DeadZone.", Path, Unknown.GetValue());
        }

        FInputBinding Binding;
        const std::optional<std::string> InputName = Table["Input"].value<std::string>();
        if (!InputName)
        {
            return MakeError("{} has a binding without Input, such as Input = \"Keyboard.W\".", Path);
        }
        const TOptional<FInputSource> Source = FInputSource::FromName(InputName->c_str());
        if (!Source.IsSet())
        {
            return MakeError("{}: '{}' is not an input. Write Keyboard.<Key>, Mouse.<Button> or Gamepad.<Input>, such as Gamepad.South.", Path, *InputName);
        }
        Binding.Source = Source.GetValue();
        if (Binding.Source.Is2D() && ActionType == EInputValueType::Axis1D)
        {
            return MakeError("{}: {} has two axes. A one-axis action takes one of them, such as Gamepad.LeftStickX.", Path, *InputName);
        }

        const std::string Trigger = Table["Trigger"].value_or(std::string("Held"));
        bool bTriggerKnown = false;
        for (const EInputTrigger Candidate : {EInputTrigger::Held, EInputTrigger::Pressed, EInputTrigger::Released, EInputTrigger::Hold})
        {
            if (FStringView(Trigger.c_str()).Equals(FInputActionFile::GetTriggerName(Candidate), ECaseSensitivity::Insensitive))
            {
                Binding.Trigger = Candidate;
                bTriggerKnown = true;
            }
        }
        if (!bTriggerKnown)
        {
            return MakeError("{}: '{}' is not a trigger. Use Held, Pressed, Released or Hold.", Path, Trigger);
        }
        Binding.HoldSeconds = static_cast<float>(Table["HoldSeconds"].value_or(0.0));
        if (Binding.Trigger == EInputTrigger::Hold && Binding.HoldSeconds <= 0.0f)
        {
            return MakeError("{}: the Hold trigger of {} needs HoldSeconds above 0, such as HoldSeconds = 0.2.", Path, *InputName);
        }

        Binding.bNegate = Table["Negate"].value_or(false);
        const std::string Axis = Table["Axis"].value_or(std::string("X"));
        if (Axis != "X" && Axis != "Y")
        {
            return MakeError("{}: Axis is \"X\" (right) or \"Y\" (forward), not '{}'.", Path, Axis);
        }
        Binding.Axis = Axis == "Y" ? EInputAxis::Y : EInputAxis::X;
        Binding.DeadZone = static_cast<float>(Table["DeadZone"].value_or(0.0));
        if (Binding.DeadZone < 0.0f || Binding.DeadZone >= 1.0f)
        {
            return MakeError("{}: DeadZone is from 0 to below 1, not {}.", Path, Binding.DeadZone);
        }
        return Binding;
    }

    /** Reads the action named Name of the context at Path */
    [[nodiscard]] static TResult<FInputActionDesc> ReadAction(const toml::table& Table, FStringView Name, const FString& Path)
    {
        static constexpr FStringView Keys[] = {"Type", "Consume", "Description", "Bindings"};
        if (const TOptional<FString> Unknown = FindUnknownKey(Table, Keys))
        {
            return MakeError("{} has the unknown key '{}'. Actions take Type, Consume, Description and Bindings.", Path, Unknown.GetValue());
        }

        FInputActionDesc Action;
        Action.Name = FString(Name);
        const std::string Type = Table["Type"].value_or(std::string("Bool"));
        bool bTypeKnown = false;
        for (const EInputValueType Candidate : {EInputValueType::Bool, EInputValueType::Axis1D, EInputValueType::Axis2D})
        {
            if (FStringView(Type.c_str()).Equals(FInputActionFile::GetTypeName(Candidate), ECaseSensitivity::Insensitive))
            {
                Action.Type = Candidate;
                bTypeKnown = true;
            }
        }
        if (!bTypeKnown)
        {
            return MakeError("{}: '{}' is not an action type. Use Bool, Axis1D or Axis2D.", Path, Type);
        }
        Action.bConsume = Table["Consume"].value_or(false);
        Action.Description = FString(Table["Description"].value_or(std::string()));

        if (const toml::array* const Bindings = Table["Bindings"].as_array())
        {
            for (const toml::node& Node : *Bindings)
            {
                const toml::table* const BindingTable = Node.as_table();
                if (BindingTable == nullptr)
                {
                    return MakeError("{}: each binding is a table, such as {{ Input = \"Keyboard.W\" }}.", Path);
                }
                TResult<FInputBinding> Binding = ReadBinding(*BindingTable, Path, Action.Type);
                if (Binding.IsError())
                {
                    return Binding.GetError();
                }
                Action.Bindings.Add(Binding.StealValue());
            }
        }
        return Action;
    }
};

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
    const toml::parse_result Parsed = toml::parse(std::string(Text.ToStdView()), std::string(FileName.ToStdView()));
    if (!Parsed)
    {
        return MakeError("{}:{}: {}.", FileName, Parsed.error().source().begin.line, Parsed.error().description());
    }
    const toml::table* const Contexts = Parsed.table()["Contexts"].as_table();
    if (Contexts == nullptr)
    {
        return MakeError("'{}' has no contexts. Add one, such as [Contexts.Gameplay].", FileName);
    }

    FInputActionSet Set;
    TMap<FString, EInputValueType> Types;
    for (const auto& [ContextKey, ContextNode] : *Contexts)
    {
        const FString ContextName(std::string(ContextKey.str()));
        const FString ContextPath = FString::Format("{}: Contexts.{}", FileName, ContextName);
        const toml::table* const ContextTable = ContextNode.as_table();
        if (ContextTable == nullptr)
        {
            return MakeError("{} is not a table.", ContextPath);
        }
        static constexpr FStringView Keys[] = {"Priority", "Description", "Actions"};
        if (const TOptional<FString> Unknown = FInputActionSetReader::FindUnknownKey(*ContextTable, Keys))
        {
            return MakeError("{} has the unknown key '{}'. Contexts take Priority, Description and Actions.", ContextPath, Unknown.GetValue());
        }

        FInputContextDesc Context;
        Context.Name = ContextName;
        Context.Priority = static_cast<int32>((*ContextTable)["Priority"].value_or(int64{0}));
        Context.Description = FString((*ContextTable)["Description"].value_or(std::string()));
        if (const toml::table* const Actions = (*ContextTable)["Actions"].as_table())
        {
            for (const auto& [ActionKey, ActionNode] : *Actions)
            {
                const FString ActionName(std::string(ActionKey.str()));
                const FString ActionPath = FString::Format("{}.Actions.{}", ContextPath, ActionName);
                const toml::table* const ActionTable = ActionNode.as_table();
                if (ActionTable == nullptr)
                {
                    return MakeError("{} is not a table.", ActionPath);
                }
                TResult<FInputActionDesc> Action = FInputActionSetReader::ReadAction(*ActionTable, ActionName, ActionPath);
                if (Action.IsError())
                {
                    return Action.GetError();
                }

                // An action that two contexts map is one action, so its type must agree
                if (const EInputValueType* const Known = Types.Find(ActionName); Known != nullptr && *Known != Action->Type)
                {
                    return MakeError("{} is {}, but another context maps {} as {}. An action has one type.", ActionPath, GetTypeName(Action->Type), ActionName, GetTypeName(*Known));
                }
                Types.Add(ActionName, Action->Type);
                Context.Actions.Add(Action.StealValue());
            }
        }
        Set.Contexts.Add(MoveTemp(Context));
    }
    return Set;
}

FStringView FInputActionFile::GetTypeName(EInputValueType Type)
{
    switch (Type)
    {
    case EInputValueType::Bool:   return "Bool";
    case EInputValueType::Axis1D: return "Axis1D";
    case EInputValueType::Axis2D: return "Axis2D";
    }
    return "Bool";
}

FStringView FInputActionFile::GetTriggerName(EInputTrigger Trigger)
{
    switch (Trigger)
    {
    case EInputTrigger::Held:     return "Held";
    case EInputTrigger::Pressed:  return "Pressed";
    case EInputTrigger::Released: return "Released";
    case EInputTrigger::Hold:     return "Hold";
    }
    return "Held";
}
