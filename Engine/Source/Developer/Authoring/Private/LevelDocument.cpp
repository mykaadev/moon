#include "LevelDocument.h"

#include "AssetImporter.h"

#include "FileSystem/FileSystem.h"
#include "FileSystem/Path.h"
#include "Reflection/PropertyText.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/Level.h"

// The name in an object file's [Object] table
struct FLevelDocumentObjectName final
{
    /** The entity's name */
    MPROPERTY()
    FString Name{};
};

MLevelDocument::MLevelDocument(MTransactions& InTransactions, const MComponentRegistry& InTypes, FStringView InContentDirectory, MPrefabLibrary* InPrefabs)
    : Transactions(InTransactions), Types(InTypes), ContentDirectory(InContentDirectory), Prefabs(InPrefabs)
{
}

void MLevelDocument::New()
{
    Clear();
    EnsureSettings();
    ++OpenCount;
}

void MLevelDocument::Clear()
{
    Transactions.GetWorld().Clear();
    Transactions.Clear();
    LevelFile.Clear();
    Saved = TMap<FString, FString>();
}

TResult<int32> MLevelDocument::Open(FStringView Reference)
{
    const FString File = GetLevelFile(ContentDirectory, Reference);
    const TResult<TArray<FString>> Texts = FLevel::ReadObjectFiles(File);
    if (Texts.IsError())
    {
        return Texts.GetError();
    }

    // The world empties first; a level that fails to load leaves it empty and untitled. The level's own settings come with its objects
    Clear();
    const TResult<TArray<FEntity>> Entities = FLevel::ReadObjects(Transactions.GetWorld(), Types, *Texts, Prefabs);
    if (Entities.IsError())
    {
        New();
        return MakeError("The level '{}' cannot open: {}", Reference, Entities.GetError().Message);
    }
    LevelFile = File;
    Saved = WriteObjects();
    EnsureSettings();
    CountedAt = UINT64_MAX;
    ++OpenCount;
    return Entities->Num();
}

TResult<int32> MLevelDocument::Save()
{
    if (IsUntitled())
    {
        return MakeError("The level has no file yet: save it with a name, as level.saveAs --name=Arena does.");
    }
    return WriteChanges();
}

TResult<int32> MLevelDocument::SaveAs(FStringView Name)
{
    if (const TResult<void> Valid = ValidateName(Name); Valid.IsError())
    {
        return Valid.GetError();
    }
    const FString Reference = FString::Format("Levels/{}", Name);
    const FString File = GetLevelFile(ContentDirectory, Reference);
    if (FFileSystem::Exists(FPath::GetDirectory(File)))
    {
        return MakeError("'{}' exists already; choose another name.", Reference);
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(FLevel::GetObjectsDirectory(File)); Made.IsError())
    {
        return Made.GetError();
    }
    if (const TResult<void> Written = FFileSystem::WriteTextFile(File, FLevel::MakeLevelFileText()); Written.IsError())
    {
        return Written.GetError();
    }
    if (const TResult<int32> Imported = FAssetImporter::ImportNewFiles(ContentDirectory); Imported.IsError())
    {
        return Imported.GetError();
    }
    LevelFile = File;
    Saved = TMap<FString, FString>();
    return WriteChanges();
}

FString MLevelDocument::GetName() const
{
    return IsUntitled() ? FString("Untitled") : FPath::GetBaseFileName(LevelFile);
}

FString MLevelDocument::GetReference() const
{
    if (IsUntitled())
    {
        return FString();
    }
    const FString Folder = FPath::Normalize(FPath::GetDirectory(LevelFile));
    const FString Content = FPath::Normalize(ContentDirectory);
    return Folder.StartsWith(Content) && Folder.Len() > Content.Len() + 1 ? Folder.Mid(Content.Len() + 1) : Folder;
}

int32 MLevelDocument::GetUnsavedCount()
{
    // Counted again only after the world changed
    if (CountedAt == Transactions.GetChangeCount())
    {
        return UnsavedCount;
    }
    const TMap<FString, FString> Now = WriteObjects();
    int32 Count = 0;
    UnsavedIds.SetNum(0);
    for (const auto& [Id, Text] : Now)
    {
        const FString* const Before = Saved.Find(Id);
        if (Before == nullptr || *Before != Text)
        {
            UnsavedIds.Add(Id);
            ++Count;
        }
    }
    for (const auto& [Id, Text] : Saved)
    {
        Count += Now.Find(Id) == nullptr ? 1 : 0;
    }
    CountedAt = Transactions.GetChangeCount();
    UnsavedCount = Count;
    return Count;
}

bool MLevelDocument::IsUnsaved(FEntity Entity)
{
    (void)GetUnsavedCount();
    return Entity.IsValid() && Entity.GetId().IsValid() && UnsavedIds.Contains(Entity.GetId().ToString());
}

TArray<FString> MLevelDocument::GetUnsavedNames() const
{
    TArray<FString> Names;
    const TMap<FString, FString> Now = WriteObjects();
    for (const FEntity Entity : Transactions.GetWorld().GetAuthoredEntities())
    {
        const FString* const Before = Saved.Find(Entity.GetId().ToString());
        const FString* const Text = Now.Find(Entity.GetId().ToString());
        if (Before == nullptr || (Text != nullptr && *Before != *Text))
        {
            Names.Add(FString(Entity.GetName()));
        }
    }

    // A deleted object's name is in its saved text
    for (const auto& [Id, Text] : Saved)
    {
        if (Now.Find(Id) == nullptr)
        {
            FLevelDocumentObjectName Header;
            (void)FPropertyText::Read(FReflection::GetStruct<FLevelDocumentObjectName>(), &Header, Text, "Object");
            Names.Add(FString::Format("{} (deleted)", Header.Name));
        }
    }
    Names.Sort();
    return Names;
}

MWorld& MLevelDocument::GetWorld() const
{
    return Transactions.GetWorld();
}

FEntity MLevelDocument::GetSettings() const
{
    return FLevel::FindSettings(Transactions.GetWorld());
}

void MLevelDocument::EnsureSettings()
{
    if (GetSettings().IsValid())
    {
        return;
    }
    const FEntity Settings = Transactions.GetWorld().CreateEntity("World Settings");
    Settings.SetId(FEntityId::New());
    Settings.Add<FLevelSettingsComponent>();
    Saved.Add(Settings.GetId().ToString(), FLevel::WriteObject(Settings, Types, Prefabs));
    CountedAt = UINT64_MAX;
}

TArray<FString> MLevelDocument::ListLevels() const
{
    TArray<FString> Levels;
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(ContentDirectory, true);
    if (Files.IsError())
    {
        return Levels;
    }
    const FString Content = FPath::Normalize(ContentDirectory);
    for (const FString& File : *Files)
    {
        if (!FPath::GetExtension(File).Equals(FLevel::FileExtension, ECaseSensitivity::Insensitive))
        {
            continue;
        }
        const FString Folder = FPath::Normalize(FPath::GetDirectory(File));
        if (FPath::GetFileName(Folder) == FPath::GetBaseFileName(File) && Folder.StartsWith(Content) && Folder.Len() > Content.Len() + 1)
        {
            Levels.Add(Folder.Mid(Content.Len() + 1));
        }
    }
    Levels.Sort();
    return Levels;
}

FString MLevelDocument::GetLevelFile(FStringView ContentDirectory, FStringView Reference)
{
    return FPath::Combine(FPath::Combine(ContentDirectory, Reference), FString::Format("{}.{}", FPath::GetFileName(Reference), FLevel::FileExtension));
}

TResult<void> MLevelDocument::ValidateName(FStringView Name)
{
    bool bValid = !Name.IsEmpty() && Name.Len() <= 64 && FChar::IsAlpha(Name[0]);
    for (const char Character : Name)
    {
        bValid = bValid && (FChar::IsAlphaNumeric(Character) || Character == '_' || Character == '-');
    }
    if (!bValid)
    {
        return MakeError("'{}' cannot name a level: use letters, digits, _ and -, starting with a letter.", Name);
    }
    return {};
}

TMap<FString, FString> MLevelDocument::WriteObjects() const
{
    TMap<FString, FString> Texts;
    for (const FEntity Entity : Transactions.GetWorld().GetAuthoredEntities())
    {
        Texts.Add(Entity.GetId().ToString(), FLevel::WriteObject(Entity, Types, Prefabs));
    }
    return Texts;
}

TResult<int32> MLevelDocument::WriteChanges()
{
    // Each file is replaced at once, so a failure leaves whole files; what was written counts as saved
    const TMap<FString, FString> Now = WriteObjects();
    int32 Changed = 0;
    for (const auto& [Id, Text] : Now)
    {
        const FString* const Before = Saved.Find(Id);
        if (Before != nullptr && *Before == Text)
        {
            continue;
        }
        const FString File = FPath::Combine(FLevel::GetObjectsDirectory(LevelFile), FString::Format("{}.{}", Id, FLevel::ObjectExtension));
        if (const TResult<void> Written = FFileSystem::WriteTextFile(File, Text); Written.IsError())
        {
            return Written.GetError();
        }
        Saved.Add(Id, Text);
        ++Changed;
    }
    TArray<FString> Deleted;
    for (const auto& [Id, Text] : Saved)
    {
        if (Now.Find(Id) == nullptr)
        {
            Deleted.Add(Id);
        }
    }
    for (const FString& Id : Deleted)
    {
        const FString File = FPath::Combine(FLevel::GetObjectsDirectory(LevelFile), FString::Format("{}.{}", Id, FLevel::ObjectExtension));
        if (const TResult<void> Removed = FFileSystem::DeleteFile(File); Removed.IsError())
        {
            return Removed.GetError();
        }
        Saved.Remove(Id);
        ++Changed;
    }
    CountedAt = UINT64_MAX;
    return Changed;
}

void FLevelCommands::Register(MCommands& Commands, MLevelDocument& Level, const TFunction<bool()>& CanEdit, const TFunction<void()>& OnLevelAdded)
{
    // Leaving a level with unsaved changes takes --discard
    const auto CheckDiscard = [&Level](const FCommandArguments& Arguments) -> TResult<void>
    {
        const FString* const Discard = Arguments.Find("discard");
        if (Level.GetUnsavedCount() > 0 && (Discard == nullptr || *Discard != "true"))
        {
            return MakeError("{} has {} unsaved {}: save with file.saveAll, or add --discard.", Level.GetName(), Level.GetUnsavedCount(), Level.GetUnsavedCount() == 1 ? "object" : "objects");
        }
        return {};
    };
    const FCommandInput Discard{.Name = "discard", .Type = "bool", .Description = "Leave the level even with unsaved changes"};

    Commands.Register({
        .Id = "level.new",
        .Title = "New Level",
        .Category = "Level",
        .Description = "Starts an empty level without a file. The undo history starts again.",
        .Inputs = {Discard},
        .CanRun = CanEdit,
        .Run = [&Level, CheckDiscard](const FCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            if (const TResult<void> Checked = CheckDiscard(Arguments); Checked.IsError())
            {
                return Checked.GetError();
            }
            Level.New();
            return FCommandResult{.Message = "Started a new level."};
        },
    });
    Commands.Register({
        .Id = "level.open",
        .Title = "Open Level",
        .Category = "Level",
        .Description = "Loads a level into the edit world, in place of the open one. The undo history starts again.",
        .Shortcut = "Ctrl O",
        .Inputs = {{.Name = "level", .Type = "FString", .bRequired = true, .Description = "The level's folder in Content, such as Levels/Arena"}, Discard},
        .CanRun = CanEdit,
        .Run = [&Level, CheckDiscard](const FCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            if (const TResult<void> Checked = CheckDiscard(Arguments); Checked.IsError())
            {
                return Checked.GetError();
            }
            const TResult<int32> Opened = Level.Open(*Arguments.Find("level"));
            if (Opened.IsError())
            {
                return Opened.GetError();
            }
            return FCommandResult{.Message = FString::Format("Opened {} ({} entities).", Level.GetName(), *Opened)};
        },
    });
    Commands.Register({
        .Id = "level.saveAs",
        .Title = "Save Level as",
        .Category = "Level",
        .Description = "Gives the level a file, Levels/Name/Name.level, and writes every object.",
        .Inputs = {{.Name = "name", .Type = "FString", .bRequired = true, .Description = "Letters, digits, _ and -, starting with a letter"}},
        .CanRun = CanEdit,
        .Run = [&Level, OnLevelAdded](const FCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const TResult<int32> Written = Level.SaveAs(*Arguments.Find("name"));
            if (Written.IsError())
            {
                return Written.GetError();
            }
            if (OnLevelAdded)
            {
                OnLevelAdded();
            }
            return FCommandResult{.Message = FString::Format("Saved {} as {} ({} objects).", Level.GetName(), Level.GetReference(), *Written)};
        },
    });
    Commands.Register({
        .Id = "file.saveAll",
        .Title = "Save All",
        .Category = "File",
        .Description = "Writes the level's objects that changed, and removes the files of the deleted ones.",
        .Shortcut = "Ctrl S",
        .Run = [&Level](const FCommandArguments&) -> TResult<FCommandResult>
        {
            const TResult<int32> Written = Level.Save();
            if (Written.IsError())
            {
                return Written.GetError();
            }
            return FCommandResult{.Message = *Written == 0 ? FString::Format("{} has nothing to save.", Level.GetName()) : FString::Format("Saved {} ({} {}).", Level.GetName(), *Written, *Written == 1 ? "file" : "files")};
        },
    });
}

void FLevelCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : {"level.new", "level.open", "level.saveAs", "file.saveAll"})
    {
        Commands.Unregister(Id);
    }
}
