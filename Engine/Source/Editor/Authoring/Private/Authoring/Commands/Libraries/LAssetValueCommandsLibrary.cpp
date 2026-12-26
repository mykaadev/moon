#include "Authoring/Commands/Libraries/LAssetValueCommandsLibrary.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Assets/Libraries/LAssetValuesLibrary.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LPropertyCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Reflection/Libraries/LPropertyPathsLibrary.h"

void LAssetValueCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Asset = FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Items/Crystal, or its id");
    const FCommandInput Path = FCommandInput::MakeRequired("path", "property", "The property, such as Price or Stops[0].Wait");

    FCommandDesc ShowDesc("asset.show", "Show Asset Values");
    ShowDesc.Category = "Asset";
    ShowDesc.Description = "Lists the values that a data asset holds, or gives one of them.";
    ShowDesc.Inputs = {Asset, FCommandInput::MakeOptional("path", "property", "Such as Price or Stops[0]; left out, all of them")};
    ShowDesc.bReadsOnly = true;
    ShowDesc.bAnswersList = true;
    ShowDesc.Run = MCommandRegistry::Bind(&Show, Context);
    Commands.Register(MoveTemp(ShowDesc));

    const auto RegisterChange = [&Commands, &Context](FCommandDesc Desc, auto Function)
    {
        Desc.Category = "Asset";
        LAuthoringCommandsLibrary::RegisterEdit(Commands, MoveTemp(Desc), Context, [&Commands, Context, Function](const FCommandArguments& Arguments)
        {
            return Function(Arguments, Context, MTransactions::FromCommands(Commands));
        });
    };

    FCommandDesc SetDesc("asset.set", "Set Asset Value");
    SetDesc.Description = "Changes one value of a data asset and saves its file.";
    SetDesc.Inputs = {Asset, Path, FCommandInput::MakeRequired("value", "text", "The value as in the file, such as 120, true or [0, 2]")};
    RegisterChange(MoveTemp(SetDesc), &Set);

    FCommandDesc AddDesc("asset.add", "Add to Asset List");
    AddDesc.Description = "Adds an element to a list of a data asset and saves its file.";
    AddDesc.Inputs = {Asset, FCommandInput::MakeRequired("path", "property", "The list, such as OnUse"),
        FCommandInput::MakeOptional("value", "text", "The element as in the file, such as { Type = \"Heal\" }; left out, its defaults"),
        FCommandInput::MakeOptional("at", "number", "The place it gets, from 0; left out, the end")};
    RegisterChange(MoveTemp(AddDesc), &Add);

    FCommandDesc RemoveDesc("asset.remove", "Remove from Asset List");
    RemoveDesc.Description = "Takes an element out of a list of a data asset and saves its file.";
    RemoveDesc.Inputs = {Asset, FCommandInput::MakeRequired("path", "property", "The element, such as OnUse[1]")};
    RegisterChange(MoveTemp(RemoveDesc), &Remove);
}

TResult<FCommandResult> LAssetValueCommandsLibrary::Show(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<MStructObject> Values = LAssetValuesLibrary::Read(*Context.Assets, *Context.Types, Entry->Id);
    ENGINE_RETURN_IF_ERROR(Values);
    return LPropertyCommandsLibrary::Get(*Values->GetStruct(), Values->Get(), Arguments.GetArgumentOr("path", ""));
}

TResult<FCommandResult> LAssetValueCommandsLibrary::Set(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, MTransactions& Transactions)
{
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    const FString& Path = Arguments.GetArgument("path");
    FString Old;
    FString New;
    ENGINE_RETURN_IF_ERROR(LAssetValuesLibrary::Change(Transactions, *Context.Assets, *Context.Types, FString::Format("Set {} of {}", Path, Name),
        Entry->Id, [&Arguments, &Context, &Path, &Old, &New](const MStructObject& Values) -> TResult<void>
    {
        const TResult<FPropertyTarget> Target = FindEditable(Values, Path);
        ENGINE_RETURN_IF_ERROR(Target);
        Old = LPropertyCommandsLibrary::Write(*Target);
        const TResult<FString> Text = LPropertyCommandsLibrary::ReadWords(*Context.Assets, *Target->Property, Arguments.GetArgument("value"));
        ENGINE_RETURN_IF_ERROR(Text);
        ENGINE_RETURN_IF_ERROR(LPropertyCommandsLibrary::Set(*Target, Path, *Text));
        New = LPropertyCommandsLibrary::Write(*Target);
        return {};
    }));
    return FCommandResult(FString::Format("Set {} of {}: {} \xE2\x86\x92 {}.", Path, Name, Old, New));
}

TResult<FCommandResult> LAssetValueCommandsLibrary::Add(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, MTransactions& Transactions)
{
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    const FString& Path = Arguments.GetArgument("path");
    const FString Number = Arguments.GetArgumentOr("at", "");
    const TOptional<int64> At = Number.View().ToInt64();
    if (!At.IsSet() && !Number.IsEmpty())
    {
        return MakeError("--at must be a whole number, such as 0 for the start of the list.");
    }
    FString Element;
    ENGINE_RETURN_IF_ERROR(LAssetValuesLibrary::Change(Transactions, *Context.Assets, *Context.Types, FString::Format("Add to {} of {}", Path, Name),
        Entry->Id, [&Arguments, &Context, &Path, &At, &Element](const MStructObject& Values) -> TResult<void>
    {
        const TResult<FPropertyTarget> Target = FindEditable(Values, Path);
        ENGINE_RETURN_IF_ERROR(Target);
        const FListInfo* const List = Target->Property->List;
        if (List == nullptr)
        {
            return MakeError("{} is not a list. asset.set changes it.", Path);
        }
        void* const Elements = Target->Property->GetAddress(Target->Object);
        const int32 Count = List->GetNum(Elements);
        const int64 Place = At.Get(Count);
        if (Place < 0 || Place > Count)
        {
            return MakeError("{} has {} elements, so a new one cannot get the place {}.", Path, Count, Place);
        }
        List->SetNum(Elements, Count + 1);
        List->MoveElement(Elements, Count, static_cast<int32>(Place));
        Element = FString::Format("{}[{}]", Path, Place);
        const FString* const Value = Arguments.FindArgument("value");
        if (Value == nullptr)
        {
            return {};
        }
        const TResult<FPropertyTarget> Added = LPropertyPathsLibrary::Find(*Values.GetStruct(), Values.Get(), Element);
        ENGINE_RETURN_IF_ERROR(Added);
        const TResult<FString> Text = LPropertyCommandsLibrary::ReadWords(*Context.Assets, *Added->Property, *Value);
        ENGINE_RETURN_IF_ERROR(Text);
        return LPropertyCommandsLibrary::Set(*Added, Element, *Text);
    }));
    return FCommandResult(FString::Format("Added {} to {}.", Element, Name));
}

TResult<FCommandResult> LAssetValueCommandsLibrary::Remove(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, MTransactions& Transactions)
{
    const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Name = MAssetRegistry::GetDisplayName(*Entry);
    const FString& Path = Arguments.GetArgument("path");
    ENGINE_RETURN_IF_ERROR(LAssetValuesLibrary::Change(Transactions, *Context.Assets, *Context.Types, FString::Format("Remove {} of {}", Path, Name),
        Entry->Id, [&Path](const MStructObject& Values) -> TResult<void>
    {
        const int32 Bracket = Path.View().FindLastChar('[');
        const TOptional<int64> Number = Path.EndsWith("]") && Bracket > 0
            ? Path.View().Mid(Bracket + 1, Path.Len() - Bracket - 2).ToInt64() : TOptional<int64>();
        if (!Number.IsSet())
        {
            return MakeError("'{}' must name an element of a list, such as OnUse[1].", Path);
        }
        ENGINE_RETURN_IF_ERROR(LPropertyPathsLibrary::Find(*Values.GetStruct(), Values.Get(), Path));
        const TResult<FPropertyTarget> List = FindEditable(Values, Path.View().Left(Bracket));
        ENGINE_RETURN_IF_ERROR(List);
        void* const Elements = List->Property->GetAddress(List->Object);
        const int32 Last = List->Property->List->GetNum(Elements) - 1;
        List->Property->List->MoveElement(Elements, static_cast<int32>(*Number), Last);
        List->Property->List->SetNum(Elements, Last);
        return {};
    }));
    return FCommandResult(FString::Format("Removed {} of {}.", Path, Name));
}

TResult<FPropertyTarget> LAssetValueCommandsLibrary::FindEditable(const MStructObject& Values, FStringView Path)
{
    const TResult<FPropertyTarget> Target = LPropertyPathsLibrary::Find(*Values.GetStruct(), Values.Get(), Path);
    ENGINE_RETURN_IF_ERROR(Target);
    if (Target->Owner != nullptr && !Target->Property->bEditable)
    {
        return MakeError("{} cannot be edited.", Path);
    }
    return Target;
}
