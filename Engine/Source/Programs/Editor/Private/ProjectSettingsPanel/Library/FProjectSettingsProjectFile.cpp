#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"

#include "Application/MApplication.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Projects/Library/FProjects.h"
#include "Components/MComponentRegistry.h"
#include "Reflection/Library/FPropertyText.h"

FProjectFileView FProjectSettings::GetProjectFile(FProjectSettingsData& Data, MEditor& Editor, bool bEditing)
{
    FProjectFileView View;
    const FString File = Editor.GetProjectFile();
    const TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(File);
    if (Loaded.IsError())
    {
        View.Error = Loaded.GetError().Message;
        return View;
    }
    View.SavedIn = FString::Format("Saved in {}", File);
    View.Name = Loaded->Name;
    View.Version = FProjectSettingsSteps::GetDraft(Data, "Project.Version", Loaded->Version, bEditing);
    View.Description = FProjectSettingsSteps::GetDraft(Data, "Project.Description", Loaded->Description, bEditing);
    FProjectSettingsSteps::DescribeAsset(Editor, Loaded->StartupScene, EAssetType::Scene, View.StartupSceneLabel, View.Scenes);
    FProjectSettingsSteps::DescribeAsset(Editor, Loaded->GameSettings, EAssetType::Data, View.GameSettingsLabel, View.DataFiles);
    if (!Loaded->GameSettings.IsValid())
    {
        for (const FStructInfo* const Struct : Editor.GetApplication().GetComponentTypes().GetStructs())
        {
            View.CreatableSettings.Add(Struct->DisplayName);
        }
    }
    return View;
}

FRunResult FProjectSettings::TypeProjectField(
    FProjectSettingsData& Data, MEditor& Editor, EProjectField Field, FStringView Text, bool bSubmitted)
{
    Data.Drafts.FindOrAdd(Field == EProjectField::Version ? FString("Project.Version") : FString("Project.Description")) = FString(Text);
    if (!bSubmitted)
    {
        return {};
    }
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Loaded.IsError())
    {
        return {.Message = Loaded.GetError().Message, .Kind = EUINotify::Warning};
    }
    FString& Value = Field == EProjectField::Version ? Loaded->Version : Loaded->Description;
    if (Value == Text)
    {
        return {};
    }
    Value = FString(Text);
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

FRunResult FProjectSettings::SetProjectAsset(FProjectSettingsData& Data, MEditor& Editor, EProjectField Field, FAssetId Id)
{
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Loaded.IsError())
    {
        return {.Message = Loaded.GetError().Message, .Kind = EUINotify::Warning};
    }
    if (Field == EProjectField::StartupScene)
    {
        Loaded->StartupScene = Id;
        return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
    }

    // The game settings take effect at once: the next Play reads the new file
    Loaded->GameSettings = Id;
    Editor.GetApplication().SetGameSettings(Id);
    Data.GameSettingsFile.Clear();
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

FRunResult FProjectSettings::EditGameSettings(FProjectSettingsData& Data, MEditor& Editor, bool bEditing,
    const TFunction<bool(const FStructInfo& Struct, void* Object)>& DrawGrid)
{
    // The file the project names, read again when that changes
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Project.IsError() || !Project->GameSettings.IsValid())
    {
        return {.Message = FString("The project names no game settings file."), .Kind = EUINotify::Warning};
    }
    const TResult<FString> File = Editor.GetApplication().GetAssetRegistry().FindSourcePath(Project->GameSettings, EAssetType::Data);
    if (File.IsError())
    {
        return {.Message = File.GetError().Message, .Kind = EUINotify::Warning};
    }
    if (Data.GameSettingsFile != File.GetValue())
    {
        const TResult<FString> Text = FFileSystem::ReadTextFile(File.GetValue());
        if (Text.IsError())
        {
            return {.Message = Text.GetError().Message, .Kind = EUINotify::Warning};
        }
        Data.GameSettingsFile = File.GetValue();
        Data.GameSettingsText = Text.GetValue();
        Data.bGameSettingsChanged = false;
    }

    // Its one table names the struct
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Data.GameSettingsText);
    const FStructInfo* const Struct = Tables.IsOk() && Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return {.Message = FString::Format("{} is not a file of game settings that the game registered: it needs one "
                                           "table, named as such a struct, such as [{}].",
                    FPath::GetFileName(File.GetValue()),
                    Types.GetStructs().IsEmpty() ? FString("ShipGameSettings")
                                                 : MComponentRegistry::GetKey(*Types.GetStructs()[0])),
            .Kind = EUINotify::Warning};
    }
    FRunResult Result;
    Struct->WithNew([&Data, &Result, &DrawGrid, Struct](void* Object)
    {
        if (const TResult<void> Read = FPropertyText::ReadDocument(
                *Struct, Object, Data.GameSettingsText, MComponentRegistry::GetKey(*Struct));
            Read.IsError())
        {
            Result = FRunResult{.Message = Read.GetError().Message, .Kind = EUINotify::Warning};
            return;
        }
        if (DrawGrid(*Struct, Object))
        {
            Data.GameSettingsText = FPropertyText::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
            Data.bGameSettingsChanged = true;
        }
    });

    // Saved once the field lets go, so a drag writes the file once
    if (Data.bGameSettingsChanged && !bEditing)
    {
        Data.bGameSettingsChanged = false;
        if (const TResult<void> Saved = FFileSystem::WriteTextFile(Data.GameSettingsFile, Data.GameSettingsText); Saved.IsError())
        {
            return {.Message = Saved.GetError().Message, .Kind = EUINotify::Warning};
        }
    }
    return Result;
}

FRunResult FProjectSettings::CreateGameSettings(FProjectSettingsData& Data, MEditor& Editor, int32 Index)
{
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    if (!Types.GetStructs().IsValidIndex(Index))
    {
        return {};
    }
    const FStructInfo& Struct = *Types.GetStructs()[Index];
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Project.IsError())
    {
        return {.Message = Project.GetError().Message, .Kind = EUINotify::Warning};
    }

    // The file, with only its table: every value is its default
    const FString Folder = FPath::Combine(FPath::Combine(FPath::GetDirectory(Editor.GetProjectFile()), "Content"), "Settings");
    const FString File = FPath::Combine(Folder, FString::Format("{}.toml", Project->Name));
    if (FFileSystem::IsFile(File))
    {
        return {.Message =
                    FString::Format("{} is there already. Pick it as the Game Settings, or move it away first.", File),
            .Kind = EUINotify::Warning};
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = EAssetType::Data;
    if (const TResult<void> Written = FFileSystem::WriteTextFile(
            File, FPropertyText::WriteDocument(Struct, Struct.Defaults, MComponentRegistry::GetKey(Struct)));
        Written.IsError())
    {
        return {.Message = Written.GetError().Message, .Kind = EUINotify::Warning};
    }
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(File)); Saved.IsError())
    {
        return {.Message = Saved.GetError().Message, .Kind = EUINotify::Warning};
    }
    if (const TResult<void> Rescanned = Editor.GetApplication().GetAssetRegistry().Rescan(); Rescanned.IsError())
    {
        return {.Message = Rescanned.GetError().Message, .Kind = EUINotify::Warning};
    }
    return SetProjectAsset(Data, Editor, EProjectField::GameSettings, Meta.Id);
}
