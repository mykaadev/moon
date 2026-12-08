#include "Input/Library/FInputActionFile.h"

#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

TResult<FInputActionSet> FInputActionFile::Load(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, EAssetType::InputActions);
    ENGINE_RETURN_IF_ERROR(SourcePath);
    const TResult<FString> Text = FFileSystem::ReadTextFile(SourcePath.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Text.GetValue(), SourcePath.GetValue());
}

TResult<FInputActionSet> FInputActionFile::Parse(FStringView Text, FStringView FileName)
{
    const TResult<TArray<FString>> ContextNames = FPropertyText::GetTableNames(Text, "Contexts");
    if (!ContextNames.IsOk() || ContextNames->IsEmpty())
    {
        return MakeError("'{}' has no contexts. Add one, such as [Contexts.Gameplay].", FileName);
    }

    FInputActionSet Set;
    TMap<FString, EInputValueType> Types;
    for (const FString& ContextName : ContextNames.GetValue())
    {
        FInputContextDesc& Context = Set.Contexts.Emplace();
        Context.Name = ContextName;
        const FString ContextTable = FString::Format("Contexts.{}", ContextName);
        ENGINE_RETURN_IF_ERROR(ReadTable(Context, Text, FileName, ContextTable, "Actions"));

        const TResult<TArray<FString>> ActionNames =
            FPropertyText::GetTableNames(Text, FString::Format("{}.Actions", ContextTable));
        for (const FString& ActionName : ActionNames.IsOk() ? ActionNames.GetValue() : TArray<FString>())
        {
            FInputActionDesc& Action = Context.Actions.Emplace();
            Action.Name = ActionName;
            const FString ActionTable = FString::Format("{}.Actions.{}", ContextTable, ActionName);
            ENGINE_RETURN_IF_ERROR(ReadTable(Action, Text, FileName, ActionTable, ""));
            ENGINE_RETURN_IF_ERROR(CheckAction(Action, FString::Format("{}: {}", FileName, ActionTable)));

            // An action that two contexts map is one action, so its type must agree
            if (const EInputValueType* const Known = Types.Find(ActionName); Known != nullptr && *Known != Action.Type)
            {
                return MakeError("{}: {} is {}, but another context maps {} as {}. An action has one type.", FileName,
                    ActionTable, GetTypeName(Action.Type), ActionName, GetTypeName(*Known));
            }
            Types.Add(ActionName, Action.Type);
        }
    }
    return Set;
}

FStringView FInputActionFile::GetTypeName(EInputValueType Type)
{
    const FEnumInfo& Enum = FReflection::GetEnum<EInputValueType>();
    return Enum.Names[Enum.Find(static_cast<int64>(Type))];
}

FStringView FInputActionFile::GetTriggerName(EInputTrigger Trigger)
{
    const FEnumInfo& Enum = FReflection::GetEnum<EInputTrigger>();
    return Enum.Names[Enum.Find(static_cast<int64>(Trigger))];
}

template <typename DescType>
TResult<void> FInputActionFile::ReadTable(
    DescType& Desc, FStringView Text, FStringView FileName, FStringView TableName, FStringView SubTable)
{
    TArray<FString> UnknownKeys;
    const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<DescType>(), &Desc, Text, TableName, &UnknownKeys);
    if (!Read.IsOk())
    {
        return MakeError("{}: {}: {}", FileName, TableName, Read.GetError().Message);
    }
    UnknownKeys.Remove(FString(SubTable));
    if (!UnknownKeys.IsEmpty())
    {
        return MakeError("{}: {} has the unknown key '{}'.", FileName, TableName, UnknownKeys[0]);
    }
    return {};
}

TResult<void> FInputActionFile::CheckAction(const FInputActionDesc& Action, const FString& Path)
{
    for (int32 Index = 0; Index < Action.Bindings.Num(); ++Index)
    {
        const FInputBinding& Binding = Action.Bindings[Index];
        if (!Binding.Input.IsValid())
        {
            return MakeError("{}: binding {} has no Input, such as Input = \"Keyboard.W\".", Path, Index);
        }
        const FString InputName = Binding.Input.GetName();
        if (Binding.Input.Is2D() && Action.Type == EInputValueType::Axis1D)
        {
            return MakeError("{}: {} has two axes. A one-axis action takes one of them, such as Gamepad.LeftStickX.", Path,
                InputName);
        }
        if (Binding.Trigger == EInputTrigger::Hold && Binding.HoldSeconds <= 0.0f)
        {
            return MakeError("{}: the Hold trigger of {} needs HoldSeconds above 0, such as HoldSeconds = 0.2.", Path,
                InputName);
        }
        if (Binding.DeadZone < 0.0f || Binding.DeadZone >= 1.0f)
        {
            return MakeError("{}: DeadZone of {} is from 0 to below 1, not {}.", Path, InputName, Binding.DeadZone);
        }
    }
    return {};
}
