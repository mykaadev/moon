#include "Input/Library/FInputActionFile.h"

#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "Input/FInputAssetTypes.h"
#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

TResult<FInputActionSet> FInputActionFile::Load(const MAssetRegistry& Assets, FAssetId Id)
{
    const TResult<FString> SourcePath = Assets.FindSourcePath(Id, FInputAssetTypes::InputActions);
    ENGINE_RETURN_IF_ERROR(SourcePath);
    const TResult<FString> Text = FFileSystem::ReadTextFile(SourcePath.GetValue());
    ENGINE_RETURN_IF_ERROR(Text);
    return Parse(Text.GetValue(), SourcePath.GetValue());
}

TResult<FInputActionSet> FInputActionFile::Parse(FStringView Text, FStringView FileName)
{
    const TResult<TArray<FString>> ContextNames = ReadTableNames(Text, FileName, "Contexts");
    ENGINE_RETURN_IF_ERROR(ContextNames);
    if (ContextNames->IsEmpty())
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
        ENGINE_RETURN_IF_ERROR(ReadTable(Context, Text, FileName, ContextTable, FStringView("Actions")));

        const TResult<TArray<FString>> ActionNames =
            ReadTableNames(Text, FileName, FString::Format("{}.Actions", ContextTable));
        ENGINE_RETURN_IF_ERROR(ActionNames);
        for (const FString& ActionName : ActionNames.GetValue())
        {
            FInputActionDesc& Action = Context.Actions.Emplace();
            Action.Name = ActionName;
            const FString ActionTable = FString::Format("{}.Actions.{}", ContextTable, ActionName);
            ENGINE_RETURN_IF_ERROR(ReadTable(Action, Text, FileName, ActionTable, TOptional<FStringView>()));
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

FString FInputActionFile::Write(const FInputActionSet& Set, FStringView Comment)
{
    FString Text = FString(Comment);
    for (const FInputContextDesc& Context : Set.Contexts)
    {
        const FString ContextTable = FString::Format("Contexts.{}", Context.Name);
        WriteTable(Text, FReflection::GetStruct<FInputContextDesc>(), &Context, ContextTable);
        for (const FInputActionDesc& Action : Context.Actions)
        {
            // Each binding has a line of its own, so a list of keys reads as one
            FInputActionDesc Values = Action;
            Values.Bindings.Clear();
            WriteTable(Text, FReflection::GetStruct<FInputActionDesc>(), &Values, FString::Format("{}.Actions.{}", ContextTable, Action.Name));
            if (Action.Bindings.IsEmpty())
            {
                continue;
            }
            Text += "Bindings = [\n";
            for (const FInputBinding& Binding : Action.Bindings)
            {
                Text += FString::Format("    {},\n", FPropertyText::WriteInlineTable(FReflection::GetStruct<FInputBinding>(), &Binding));
            }
            Text += "]\n";
        }
    }
    return Text;
}

void FInputActionFile::WriteTable(FString& Out, const FStructInfo& Struct, const void* Object, FStringView TableName)
{
    Out += FString::Format("{}[{}]\n{}", Out.IsEmpty() ? "" : "\n", TableName, FPropertyText::Write(Struct, Object, false, TableName));
}

FString FInputActionFile::ReadComment(FStringView Text)
{
    int32 End = 0;
    while (End < Text.Len() && Text[End] == '#')
    {
        const int32 Line = Text.RightChop(End).Find("\n");
        End = Line == IndexNone ? Text.Len() : End + Line + 1;
    }
    return FString(Text.Left(End));
}

FStringView FInputActionFile::GetTypeName(EInputValueType Type)
{
    return GetEnumName(FReflection::GetEnum<EInputValueType>(), static_cast<int64>(Type));
}

FStringView FInputActionFile::GetTriggerName(EInputTrigger Trigger)
{
    return GetEnumName(FReflection::GetEnum<EInputTrigger>(), static_cast<int64>(Trigger));
}

FStringView FInputActionFile::GetEnumName(const FEnumInfo& Enum, int64 Value)
{
    const int32 Index = Enum.Find(Value);
    return Index != IndexNone ? Enum.Names[Index] : FStringView("Unknown");
}

TResult<TArray<FString>> FInputActionFile::ReadTableNames(FStringView Text, FStringView FileName, FStringView Under)
{
    TArray<FString> OtherKeys;
    const TResult<TArray<FString>> Names = FPropertyText::GetTableNames(Text, Under, &OtherKeys);
    if (!Names.IsOk())
    {
        return MakeError("{}: {}", FileName, Names.GetError().Message);
    }
    if (!OtherKeys.IsEmpty())
    {
        return MakeError("{}: {}.{} must be a table, such as [{}.{}].", FileName, Under, OtherKeys[0], Under, OtherKeys[0]);
    }
    return Names;
}

template <typename DescType>
TResult<void> FInputActionFile::ReadTable(
    DescType& Desc, FStringView Text, FStringView FileName, FStringView TableName, TOptional<FStringView> SubTable)
{
    TArray<FString> UnknownKeys;
    const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<DescType>(), &Desc, Text, TableName, &UnknownKeys);
    if (!Read.IsOk())
    {
        return MakeError("{}: {}: {}", FileName, TableName, Read.GetError().Message);
    }
    if (SubTable.IsSet())
    {
        UnknownKeys.Remove(FString(*SubTable));
    }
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
        const bool bOneAxis = Action.Type == EInputValueType::Axis1D || Action.Type == EInputValueType::Delta1D;
        if (Binding.Input.Is2D() && bOneAxis)
        {
            return MakeError("{}: {} has two axes. A one-axis action takes one of them, such as {}X.", Path, InputName,
                InputName);
        }
        const bool bDelta = Action.Type == EInputValueType::Delta1D || Action.Type == EInputValueType::Delta2D;
        if (Binding.Input.IsMotion() && !bDelta)
        {
            return MakeError("{}: {} tells how far it moved in the frame. Give the action Type = \"{}\".", Path, InputName,
                GetTypeName(Action.Type == EInputValueType::Axis2D ? EInputValueType::Delta2D : EInputValueType::Delta1D));
        }
        if (Binding.Input.IsMotion() && (Binding.Trigger != EInputTrigger::Held || Binding.DeadZone != 0.0f))
        {
            return MakeError("{}: {} is never down or up, so it takes no Trigger and no DeadZone.", Path, InputName);
        }
        if (Binding.Trigger == EInputTrigger::Hold && Binding.HoldSeconds <= 0.0f)
        {
            return MakeError("{}: the Hold trigger of {} needs HoldSeconds above 0, such as HoldSeconds = 0.2.", Path,
                InputName);
        }
        if (Binding.Scale <= 0.0f)
        {
            return MakeError("{}: Scale of {} is above 0, not {}. Set bNegate = true to turn the value around.", Path, InputName,
                Binding.Scale);
        }
        if (Binding.DeadZone < 0.0f || Binding.DeadZone >= 1.0f)
        {
            return MakeError("{}: DeadZone of {} is from 0 to below 1, not {}.", Path, InputName, Binding.DeadZone);
        }
    }
    return {};
}
