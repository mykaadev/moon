#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"

#include "Authoring/Commands/Libraries/LAssetFilesLibrary.h"
#include "Authoring/Commands/Libraries/LAssetFoldersLibrary.h"
#include "Authoring/Commands/Libraries/LAssetMovesLibrary.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LIdSearchLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

/** The mark between a scene and one of its objects in a reference's place */
static constexpr FStringView ObjectMark = " \xE2\x80\xBA ";

void LAssetCommandsLibrary::Register(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Asset = FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Sprites/Ship, or its id");
    const FCommandInput Assets = FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content, or its id; several with commas between");
    const FCommandInput Folder = FCommandInput::MakeOptional(
        "folder", "folder in Content", "Such as Sprites/Ships; left out, the top of Content");

    FCommandDesc Import("asset.import", "Import Asset");
    Import.Category = "Asset";
    Import.Description = "Copies files into a folder of Content and makes each an asset with a new id: a model, an image, "
        "a sound, a font, a data or an input file. A new one is imported as the others of its type in the folder are, when "
        "those agree.";
    Import.Inputs = {
        FCommandInput::MakeRequired("file", "path", "The file to copy; several with | between"),
        Folder,
        FCommandInput::MakeOptional("replace", "bool", "A file of the folder with the same name takes the new contents and "
            "keeps its id and settings; left out, the new one gets _2 after its name"),
        FCommandInput::MakeOptional("asset", "asset", "The asset that the file takes the place of, whatever its name"),
        FCommandInput::MakeOptional("settings", "text", "How the new ones are imported, as at the top of an .asset file, such as "
            "Scale=0.01; left out, as their neighbors are"),
    };
    LAuthoringCommandsLibrary::RunOnlyInEditing(Import, Context);
    Import.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Import, Context);
    Commands.Register(MoveTemp(Import));

    FCommandDesc Reimport("asset.reimport", "Reimport Asset");
    Reimport.Category = "Asset";
    Reimport.Description = "Imports an asset again from the file it was imported from, keeping its id and settings.";
    Reimport.Inputs = {Asset};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Reimport, Context);
    Reimport.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Reimport, Context);
    Commands.Register(MoveTemp(Reimport));

    FCommandDesc Create("asset.create", "New Asset");
    Create.Category = "Asset";
    Create.Description = "Makes a new asset with a new id in a folder of Content: a scene, a data asset, a material or "
        "any other type that the editor can make. A name that is taken gets _2 after it.";
    Create.Inputs = {
        FCommandInput::MakeRequired("name", "text", "The file's name, without its extension"),
        Folder,
        FCommandInput::MakeOptional("type", "asset type", "Such as Material; left out, Data"),
        FCommandInput::MakeOptional("text", "text", "The file's TOML text; left out, that of a new one"),
    };
    LAuthoringCommandsLibrary::RunOnlyInEditing(Create, Context);
    Create.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Create, Context);
    Commands.Register(MoveTemp(Create));

    FCommandDesc Rename("asset.rename", "Rename Asset");
    Rename.Category = "Asset";
    Rename.Description = "Renames an asset's file. It keeps its id, so every reference to it still leads there.";
    Rename.Inputs = {Asset, FCommandInput::MakeRequired("name", "text", "The new name, without the extension")};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Rename, Context);
    Rename.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Rename, Context);
    Commands.Register(MoveTemp(Rename));

    FCommandDesc Duplicate("asset.duplicate", "Duplicate Asset");
    Duplicate.Category = "Asset";
    Duplicate.Description = "Copies an asset beside it, named with _2 after it, with a new id. The copy of a module's "
        "asset goes into the project, where it can change.";
    Duplicate.Inputs = {Assets,
        FCommandInput::MakeOptional("folder", "folder in Content", "Where the copy goes; left out, beside the asset")};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Duplicate, Context);
    Duplicate.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Duplicate, Context);
    Commands.Register(MoveTemp(Duplicate));

    FCommandDesc Move("asset.move", "Move Asset");
    Move.Category = "Asset";
    Move.Description = "Moves an asset to another folder of Content; it keeps its id and every reference to it.";
    Move.Inputs = {Assets, Folder};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Move, Context);
    Move.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Move, Context);
    Commands.Register(MoveTemp(Move));

    FCommandDesc Table("table.make", "Make Data Table");
    Table.Category = "Asset";
    Table.Description = "Puts data assets of one type into a new table, one file with a row for each. Each row stays an asset with its id, so every "
        "reference still leads there. Move a row to a folder and it is a file of its own again.";
    Table.Inputs = {
        FCommandInput::MakeOptional("folder", "folder in Content", "The data assets right in this folder; the table takes its place and name"),
        FCommandInput::MakeOptional("asset", "assets", "These assets instead, with commas between them"),
        FCommandInput::MakeOptional("name", "text", "The table's name; left out, that of the folder"),
    };
    LAuthoringCommandsLibrary::RunOnlyInEditing(Table, Context);
    Table.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::MakeTable, Context);
    Commands.Register(MoveTemp(Table));

    FCommandDesc Split("table.split", "Turn Table into Files");
    Split.Category = "Asset";
    Split.Description = "Makes each row of a table a file of its own, in a folder with the table's name. The rows keep their ids, so every reference still leads there.";
    Split.Inputs = {FCommandInput::MakeRequired("asset", "table", "The data table"), FCommandInput::MakeOptional("force", "bool", "Also when something points at the table itself")};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Split, Context);
    Split.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::SplitTable, Context);
    Commands.Register(MoveTemp(Split));

    FCommandDesc Delete("asset.delete", "Delete Asset");
    Delete.Category = "Asset";
    Delete.Description = "Moves an asset's files to the project's Saved/Deleted folder, from where Undo File Change "
        "brings them back. Refuses while something points at it, unless forced.";
    Delete.Inputs = {Assets, FCommandInput::MakeOptional("force", "bool", "Delete even when references will break")};
    Delete.bDestructive = true;
    LAuthoringCommandsLibrary::RunOnlyInEditing(Delete, Context);
    Delete.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Delete, Context);
    Commands.Register(MoveTemp(Delete));

    FCommandDesc Undo("asset.undo", "Undo File Change");
    Undo.Category = "Asset";
    Undo.Description = "Takes back the latest import, copy, rename, move or delete of assets or folders. The scene's own "
        "history is apart: Undo.";
    Undo.RunsWhen = "while the game is stopped and there is a file change to take back";
    Undo.CanRun = [CanEdit = Context.CanEdit, History = Context.FileHistory]()
    {
        return History != nullptr && History->CanUndo() && (!CanEdit || CanEdit());
    };
    Undo.Run = MCommandRegistry::Bind(&LAssetMovesLibrary::Undo, Context);
    Commands.Register(MoveTemp(Undo));

    FCommandDesc Redo("asset.redo", "Redo File Change");
    Redo.Category = "Asset";
    Redo.Description = "Does again the last file change that was undone.";
    Redo.RunsWhen = "while the game is stopped and a file change was just taken back";
    Redo.CanRun = [CanEdit = Context.CanEdit, History = Context.FileHistory]()
    {
        return History != nullptr && History->CanRedo() && (!CanEdit || CanEdit());
    };
    Redo.Run = MCommandRegistry::Bind(&LAssetMovesLibrary::Redo, Context);
    Commands.Register(MoveTemp(Redo));
    RegisterFolders(Commands, Context);

    FCommandDesc List("asset.list", "List Assets");
    List.Category = "Asset";
    List.Description = "Lists the assets of the project and of the engine: name, type, path and id.";
    List.Inputs = {FCommandInput::MakeOptional("type", "asset type", "Only the assets of this type, such as Material")};
    List.bReadsOnly = true;
    List.bAnswersList = true;
    List.Run = MCommandRegistry::Bind(&LAssetCommandsLibrary::List, Context);
    Commands.Register(MoveTemp(List));

    FCommandDesc Cook("asset.cook", "Prepare Assets for a Game");
    Cook.Category = "Asset";
    Cook.Description = "Cuts models into clusters, compresses their images, and makes the shaders of material graphs, so that a game loads fast; can take minutes.";
    Cook.Inputs = {
        FCommandInput::MakeOptional("asset", "asset",
            "The name of a model or a material graph, its path in Content, or its id; left out, all of them"),
    };
    Cook.Run = MCommandRegistry::Bind(&LAssetFilesLibrary::Cook, Context);
    Commands.Register(MoveTemp(Cook));
}

TResult<FCommandResult> LAssetCommandsLibrary::List(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const FString* const Type = Arguments.FindArgument("type");
    if (Type != nullptr && Context.Assets->GetAssetTypes().FindDesc(FName::FromRuntime(*Type)) == nullptr)
    {
        return MakeError("There is no type of asset called '{}'.", *Type);
    }
    FCommandResult Result;
    FCommandTable& Table = Result.Table.Emplace();
    Table.Columns = {"Name", "Type", "Path", "Id"};
    for (const FAssetEntry& Entry : Type != nullptr ? Context.Assets->GetEntries(FName::FromRuntime(*Type)) : Context.Assets->GetEntries())
    {
        Table.Rows.Add({MAssetRegistry::GetDisplayName(Entry), FString(Entry.Type.GetText()), Context.Assets->GetDisplayPath(Entry),
            Entry.Id.ToString()});
    }
    return Result;
}

void LAssetCommandsLibrary::RegisterFolders(MCommandRegistry& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Folder = FCommandInput::MakeRequired("folder", "folder in Content", "Such as Sprites/Ships");

    FCommandDesc Create("folder.create", "New Folder");
    Create.Category = "Asset";
    Create.Description = "Makes an empty folder in Content.";
    Create.Inputs = {Folder};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Create, Context);
    Create.Run = MCommandRegistry::Bind(&LAssetFoldersLibrary::Create, Context);
    Commands.Register(MoveTemp(Create));

    FCommandDesc Move("folder.move", "Move Folder");
    Move.Category = "Asset";
    Move.Description = "Moves or renames a folder of Content with everything in it. Every asset keeps its id, so nothing "
        "that points at one breaks.";
    Move.Inputs = {Folder, FCommandInput::MakeRequired("to", "folder in Content", "The new path, such as Art/Ships")};
    LAuthoringCommandsLibrary::RunOnlyInEditing(Move, Context);
    Move.Run = MCommandRegistry::Bind(&LAssetFoldersLibrary::Move, Context);
    Commands.Register(MoveTemp(Move));

    FCommandDesc Delete("folder.delete", "Delete Folder");
    Delete.Category = "Asset";
    Delete.Description = "Moves a folder of Content with everything in it to the project's Saved/Deleted folder, from "
        "where Undo File Change brings it back. Refuses while something outside points at one of its assets, unless forced.";
    Delete.Inputs = {Folder, FCommandInput::MakeOptional("force", "bool", "Delete even when references will break")};
    Delete.bDestructive = true;
    LAuthoringCommandsLibrary::RunOnlyInEditing(Delete, Context);
    Delete.Run = MCommandRegistry::Bind(&LAssetFoldersLibrary::Delete, Context);
    Commands.Register(MoveTemp(Delete));
}

TResult<TArray<FAssetImport>> LAssetCommandsLibrary::PlanImport(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    return LAssetFilesLibrary::PlanImport(Arguments, Context);
}

FAssetUsers LAssetCommandsLibrary::FindUsers(FAssetId Id, const FAuthoringCommandContext& Context)
{
    return FindUsers(TArrayView<const FAssetId>(&Id, 1), Context);
}

FAssetUsers LAssetCommandsLibrary::FindUsers(TArrayView<const FAssetId> Ids, const FAuthoringCommandContext& Context)
{
    FAssetUsers Users;
    if (Context.Assets == nullptr || Ids.IsEmpty())
    {
        return Users;
    }
    const auto AddFrom = [&Users, &Ids, &Context](const FAssetTexts& Texts, const FString& Where, FAssetId Holder)
    {
        FString Reason = Texts.Unread;
        for (const FString& Text : Texts.Texts)
        {
            // A text without an id needs no closer look, which most files are
            const bool bMentions = LIdSearchLibrary::FindAssetIds(Text).ContainsByPredicate([&Ids](FAssetId Id) { return Ids.Contains(Id); });
            if (!bMentions)
            {
                continue;
            }
            const TResult<TArray<FFoundId>> Found = LAssetFilesLibrary::FindIds(Texts, Text, Context);
            if (Found.IsError())
            {
                Reason = Found.GetError().Message;
                continue;
            }
            for (const FFoundId& Use : *Found)
            {
                if (Ids.Contains(FAssetId(Use.Id)))
                {
                    Users.References.Add(FAssetReference(
                        Texts.bObjects ? FString::Format("{}{}{}", Where, ObjectMark, Use.ObjectName) : Where, Use.Field, Holder));
                }
            }
        }
        if (!Reason.IsEmpty())
        {
            Users.Unread.Add(FUnreadAsset(Where, MoveTemp(Reason), Holder));
        }
    };
    LAssetFilesLibrary::VisitSources(Context, Ids, AddFrom);
    return Users;
}

FAssetLinks LAssetCommandsLibrary::FindLinks(const FAuthoringCommandContext& Context)
{
    FAssetLinks Links;
    if (Context.Assets == nullptr)
    {
        return Links;
    }
    const auto AddFrom = [&Links, &Context](const FAssetTexts& Texts, const FString& Where, FAssetId Holder)
    {
        FString Reason = Texts.Unread;
        for (const FString& Text : Texts.Texts)
        {
            const TResult<TArray<FFoundId>> Found = LAssetFilesLibrary::FindIds(Texts, Text, Context);
            if (Found.IsError())
            {
                Reason = Found.GetError().Message;
                continue;
            }
            for (const FFoundId& Use : *Found)
            {
                if (const FAssetId Used = FAssetId(Use.Id); Used != Holder)
                {
                    Links.Links.Add(FAssetLink(FAssetReference(
                        Texts.bObjects ? FString::Format("{}{}{}", Where, ObjectMark, Use.ObjectName) : Where, Use.Field, Holder), Used));
                }
            }
        }
        if (!Reason.IsEmpty())
        {
            Links.Unread.Add(FUnreadAsset(Where, MoveTemp(Reason), Holder));
        }
    };
    LAssetFilesLibrary::VisitSources(Context, {}, AddFrom);
    return Links;
}

TArray<FAssetId> LAssetCommandsLibrary::FindDependencies(FAssetId Id, const FAuthoringCommandContext& Context)
{
    TArray<FAssetId> Dependencies;
    const FAssetEntry* const Entry = Context.Assets != nullptr ? Context.Assets->FindAsset(Id) : nullptr;
    if (Entry == nullptr)
    {
        return Dependencies;
    }
    const FAssetTexts Texts = LAssetFilesLibrary::ReadTexts(*Entry, Context);
    for (const FString& Text : Texts.Texts)
    {
        const TResult<TArray<FFoundId>> Found = LAssetFilesLibrary::FindIds(Texts, Text, Context);
        if (Found.IsError())
        {
            continue;
        }
        for (const FFoundId& Use : *Found)
        {
            const FAssetId Used = FAssetId(Use.Id);
            if (Used != Id && Context.Assets->FindAsset(Used) != nullptr)
            {
                Dependencies.AddUnique(Used);
            }
        }
    }
    return Dependencies;
}

TResult<void> LAssetCommandsLibrary::CheckName(FStringView Name, FStringView Noun)
{
    const FStringView Trimmed = Name.TrimStartAndEnd();
    if (Trimmed.IsEmpty() || Trimmed != Name || Name == "." || Name == ".." || Name.Contains("/") || Name.Contains("\\")
        || Name.Contains(":"))
    {
        return MakeError("'{}' cannot name {}: give a name without slashes or colons.", Name, Noun);
    }
    return {};
}

TResult<void> LAssetCommandsLibrary::CheckRename(const FAssetEntry& Entry, FStringView Name, const MAssetRegistry& Assets)
{
    ENGINE_RETURN_IF_ERROR(CheckName(Name, "a file"));
    const FString Path = LPathLibrary::Normalize(GetRenamedPath(Entry, Name));
    const bool bTaken = Assets.GetEntries().ContainsByPredicate([&Entry, &Path](const FAssetEntry& Other)
    {
        return Other.Id != Entry.Id && Path.Equals(LPathLibrary::Normalize(Other.File), ECaseSensitivity::Insensitive);
    });
    return bTaken ? MakeError("There is already a file named {} here.", Name) : TResult<void>();
}

FString LAssetCommandsLibrary::GetRenamedPath(const FAssetEntry& Entry, FStringView Name)
{
    return LPathLibrary::Combine(LPathLibrary::GetDirectory(Entry.File), FString::Format("{}{}", Name, LPathLibrary::GetDottedExtension(Entry.File)));
}

TResult<FString> LAssetCommandsLibrary::CheckFolder(FStringView Folder, const MAssetRegistry& Assets)
{
    // The path people see starts with Content, which may be left out
    FString Normalized = LPathLibrary::Normalize(Folder);
    if (Normalized == "Content")
    {
        return FString();
    }
    if (Normalized.StartsWith("Content/"))
    {
        Normalized = FString(Normalized.View().Mid(FStringView("Content/").Len()));
    }
    else
    {
        for (const FModuleContent& Content : Assets.GetModuleContent())
        {
            if (Normalized == Content.Module || Normalized.StartsWith(FString::Format("{}/", Content.Module)))
            {
                return MakeError("'{}' belongs to the module {}, whose files cannot change. For a folder of the project, "
                                 "give Content/{}.", Folder, Content.Module, Normalized);
            }
        }
    }
    if (Normalized.Contains("..") || Normalized.Contains(":") || Normalized.StartsWith("/"))
    {
        return MakeError("'{}' is not a folder in Content: give a path such as Sprites/Ships.", Normalized);
    }
    return Normalized;
}
