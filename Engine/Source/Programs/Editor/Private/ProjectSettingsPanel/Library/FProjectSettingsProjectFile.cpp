#include "Assets/FAssetsAssetTypes.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"

#include "Application/MApplication.h"
#include "Commands/MCommandArguments.h"
#include "Components/MComponentRegistry.h"
#include "Input/FInputAssetTypes.h"
#include "MEditor.h"
#include "Projects/Library/FProjects.h"
#include "Reflection/Library/FPropertyText.h"
#include "World/FWorldAssetTypes.h"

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
    FProjectSettingsSteps::DescribeAsset(Editor, Loaded->StartupScene, FWorldAssetTypes::Scene, View.StartupSceneLabel, View.Scenes);
    FProjectSettingsSteps::DescribeAsset(
        Editor, Loaded->InputActions, FInputAssetTypes::InputActions, View.InputActionsLabel, View.InputFiles);
    FProjectSettingsSteps::DescribeAsset(Editor, Loaded->GameSettings, FAssetsAssetTypes::Data, View.GameSettingsLabel, View.DataFiles);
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
        return {.Message = Loaded.GetError().Message, .Type = EUINotify::Warning};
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
        return {.Message = Loaded.GetError().Message, .Type = EUINotify::Warning};
    }
    if (Field == EProjectField::StartupScene)
    {
        Loaded->StartupScene = Id;
        return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
    }

    // The input actions and the game settings take effect at once: the next Play reads the new file
    if (Field == EProjectField::InputActions)
    {
        Loaded->InputActions = Id;
        Editor.GetApplication().SetProjectInputActions(Id);
        return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
    }
    Loaded->GameSettings = Id;
    Editor.GetApplication().SetGameSettings(Id);
    Data.GameSettingsId = FAssetId();
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

FRunResult FProjectSettings::EditGameSettings(FProjectSettingsData& Data, MEditor& Editor, bool bEditing,
    const TFunction<bool(const FStructInfo& Struct, void* Object)>& DrawGrid)
{
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Project.IsError() || !Project->GameSettings.IsValid())
    {
        return {.Message = FString("The project names no game settings file."), .Type = EUINotify::Warning};
    }
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();

    // The file the project names becomes the draft, read again when that changes or until it reads: it reads as the
    // one registered struct whose table it holds
    if (Data.GameSettingsId != Project->GameSettings)
    {
        Data.GameSettingsText.Clear();
        Data.bGameSettingsChanged = false;
        const TResult<const FStructInfo*> Found = Application.FindGameSettingsStruct(Project->GameSettings);
        if (Found.IsError())
        {
            return {.Message = Found.GetError().Message, .Type = EUINotify::Warning};
        }
        TResult<void> Read;
        Found.GetValue()->WithNew([&Data, &Application, &Read, &Project, Struct = Found.GetValue()](void* Object)
        {
            Read = Application.ReadGameSettings(Project->GameSettings, *Struct, Object);
            if (Read.IsOk())
            {
                Data.GameSettingsText = FPropertyText::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
            }
        });
        if (Read.IsError())
        {
            return {.Message = Read.GetError().Message, .Type = EUINotify::Warning};
        }
        Data.GameSettingsId = Project->GameSettings;
    }
    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Data.GameSettingsText);
    const FStructInfo* const Struct = Tables.IsOk() && Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return {};
    }

    // Saved once the field lets go, so a drag writes the file once
    FRunResult Result;
    Struct->WithNew([&Data, &Result, &DrawGrid, &Application, Struct, bEditing](void* Object)
    {
        if (const TResult<void> Read = FPropertyText::ReadDocument(
                *Struct, Object, Data.GameSettingsText, MComponentRegistry::GetKey(*Struct));
            Read.IsError())
        {
            Result = FRunResult{.Message = Read.GetError().Message, .Type = EUINotify::Warning};
            return;
        }
        if (DrawGrid(*Struct, Object))
        {
            Data.GameSettingsText = FPropertyText::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
            Data.bGameSettingsChanged = true;
        }
        if (Data.bGameSettingsChanged && !bEditing)
        {
            Data.bGameSettingsChanged = false;
            if (const TResult<void> Saved = Application.WriteGameSettings(Data.GameSettingsId, *Struct, Object); Saved.IsError())
            {
                Result = FRunResult{.Message = Saved.GetError().Message, .Type = EUINotify::Warning};
            }
        }
    });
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
        return {.Message = Project.GetError().Message, .Type = EUINotify::Warning};
    }

    // The file, with only its table: every value is its default
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Project->Name);
    Arguments.SetArgument("folder", "Settings");
    Arguments.SetArgument("text", FPropertyText::WriteDocument(Struct, Struct.Defaults, MComponentRegistry::GetKey(Struct)));
    const TOptional<FCommandResult> Created = Editor.RunCommand("asset.create", Arguments);
    if (!Created.IsSet())
    {
        return {};
    }
    // The command's message names the file, which has _2 after it when one of that name was there already
    const FRunResult Set = SetProjectAsset(Data, Editor, EProjectField::GameSettings, FAssetId{Created->Asset});
    return Set.Message.IsEmpty() ? FRunResult{.Message = Created->Message} : Set;
}
