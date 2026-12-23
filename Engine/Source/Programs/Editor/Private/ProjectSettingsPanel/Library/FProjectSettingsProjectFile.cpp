#include "Assets/FAssetsAssetTypes.h"
#include "ProjectSettingsPanel/Library/FProjectSettings.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Components/MComponentRegistry.h"
#include "Input/FInputAssetTypes.h"
#include "Common/Library/FEditorFields.h"
#include "MEditor.h"
#include "Properties/Library/FProperties.h"
#include "Projects/Library/FProjects.h"
#include "Rendering/MTexture.h"
#include "Reflection/Library/FPropertyText.h"
#include "Thumbnails/Library/FAssetThumbnails.h"
#include "World/FWorldAssetTypes.h"

FProjectFileView FProjectSettings::GetProjectFile(MEditor& Editor)
{
    FProjectFileView View;
    const FString File = Editor.GetProjectFile();
    const TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(File);
    if (Loaded.IsError())
    {
        View.Error = Loaded.GetError().Message;
        return View;
    }
    View.Name = Loaded->Name;
    View.Title = Loaded->Title;
    const FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    View.Icon = FProperties::DescribeAssetField(Loaded->Icon, Context);
    View.Version = Loaded->Version;
    View.Description = Loaded->Description;
    View.StartupScene = FProperties::DescribeAssetField(Loaded->StartupScene, Context);
    const FPropertyPickerView Scenes = FProperties::DescribeAssets(FWorldAssetTypes::Scene, Loaded->StartupScene, Context);
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    View.bEveryScene = Loaded->Scenes.IsEmpty();
    for (int32 Index = 1; Index < Scenes.Assets.Num(); ++Index)
    {
        FAssetChoiceView& Shared = View.SharedScenes.Emplace();
        Shared.Id = Scenes.Assets[Index];
        Shared.Label = Scenes.Choices[Index];
        Shared.Path = Registry.GetDisplayPath(*Registry.FindAsset(Shared.Id));
        Shared.bChosen = Loaded->HasScene(Shared.Id);
        Shared.bLocked = Shared.Id == Loaded->StartupScene;
    }
    View.InputActions = FProperties::DescribeAssetField(Loaded->InputActions, Context);
    View.GameSettings = FProperties::DescribeAssetField(Loaded->GameSettings, Context);
    if (!Loaded->GameSettings.IsValid())
    {
        for (const FStructInfo* const Struct : Editor.GetApplication().GetComponentTypes().GetStructs())
        {
            View.CreatableSettings.Add(Struct->DisplayName);
        }
    }
    return View;
}

FName FProjectSettings::GetAssetType(EProjectField Field)
{
    switch (Field)
    {
    case EProjectField::Icon:
        return FAssetsAssetTypes::Texture;
    case EProjectField::StartupScene:
        return FWorldAssetTypes::Scene;
    case EProjectField::InputActions:
        return FInputAssetTypes::InputActions;
    case EProjectField::GameSettings:
        return FAssetsAssetTypes::Data;
    case EProjectField::Title:
    case EProjectField::Version:
    case EProjectField::Description:
        break;
    }
    return FName();
}

FPropertyPickerView FProjectSettings::DescribeProjectAssets(MEditor& Editor, EProjectField Field)
{
    const TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Loaded.IsError())
    {
        return FPropertyPickerView();
    }
    const FPropertyGridContext Context = FEditorFields::MakeContext(Editor);
    switch (Field)
    {
    case EProjectField::Icon:
        return FProperties::DescribeAssets(GetAssetType(Field), Loaded->Icon, Context);
    case EProjectField::StartupScene:
        return FProperties::DescribeAssets(GetAssetType(Field), Loaded->StartupScene, Context);
    case EProjectField::InputActions:
        return FProperties::DescribeAssets(GetAssetType(Field), Loaded->InputActions, Context);
    case EProjectField::GameSettings:
        return FProperties::DescribeAssets(GetAssetType(Field), Loaded->GameSettings, Context);
    case EProjectField::Title:
    case EProjectField::Version:
    case EProjectField::Description:
        break;
    }
    return FPropertyPickerView();
}

TResult<FString> FProjectSettings::SetProjectField(MEditor& Editor, EProjectField Field, FStringView Text)
{
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Loaded);
    FString& Value = Field == EProjectField::Title ? Loaded->Title : (Field == EProjectField::Version ? Loaded->Version : Loaded->Description);
    Value = FString(Text);
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

TResult<FString> FProjectSettings::SetSharedScene(MEditor& Editor, FAssetId Scene, bool bShared)
{
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Loaded);

    // The list names each scene that goes in, and is empty when that is every one
    TArray<FAssetId> Scenes;
    bool bEvery = true;
    for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries(FWorldAssetTypes::Scene))
    {
        if (Entry.Id == Scene ? bShared : Loaded->HasScene(Entry.Id))
        {
            Scenes.Add(Entry.Id);
            continue;
        }
        bEvery = false;
    }
    if (!bEvery && Scenes.IsEmpty())
    {
        return MakeError("A shared game needs at least one scene.");
    }
    Loaded->Scenes = bEvery ? TArray<FAssetId>() : MoveTemp(Scenes);
    return FProjectSettingsSteps::SaveProject(Editor, Loaded.GetValue());
}

TResult<FString> FProjectSettings::SetProjectAsset(FProjectSettingsData& Data, MEditor& Editor, EProjectField Field, FAssetId Id)
{
    TResult<FProjectDescriptor> Loaded = FProjects::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Loaded);
    if (Field == EProjectField::StartupScene || Field == EProjectField::Icon)
    {
        (Field == EProjectField::Icon ? Loaded->Icon : Loaded->StartupScene) = Id;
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

TResult<void> FProjectSettings::EditGameSettings(FProjectSettingsData& Data, MEditor& Editor, bool bEditing,
    const TFunction<bool(const FStructInfo& Struct, void* Object)>& DrawGrid)
{
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    if (Project.IsError() || !Project->GameSettings.IsValid())
    {
        return MakeError("The project names no game settings file.");
    }
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();

    // The file can change elsewhere, such as in its own tab, also while this page is hidden; an edit that is being made comes first
    if (!Data.bGameSettingsChanged)
    {
        const MAssetRegistry& Registry = Application.GetSubsystem<MAssetRegistry>();
        const bool bFileChanged = Registry.GetChangedAssets(Data.SeenChanges).Contains(Data.GameSettingsId);
        Data.SeenChanges = Registry.GetChangeCount();
        if (bFileChanged)
        {
            Data.GameSettingsId = FAssetId();
        }
    }

    // The project's named file becomes the draft, read again when it changes or until it reads
    if (Data.GameSettingsId != Project->GameSettings)
    {
        Data.GameSettingsText.Clear();
        Data.bGameSettingsChanged = false;
        const TResult<const FStructInfo*> Found = Application.FindGameSettingsStruct(Project->GameSettings);
        ENGINE_RETURN_IF_ERROR(Found);
        TResult<void> Read;
        Found.GetValue()->WithNew([&Data, &Application, &Read, &Project, Struct = Found.GetValue()](void* Object)
        {
            Read = Application.ReadGameSettings(Project->GameSettings, *Struct, Object);
            if (Read.IsOk())
            {
                Data.GameSettingsText = FPropertyText::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
            }
        });
        ENGINE_RETURN_IF_ERROR(Read);
        Data.GameSettingsId = Project->GameSettings;
    }
    const TResult<TArray<FString>> Tables = FPropertyText::GetTableNames(Data.GameSettingsText);
    const FStructInfo* const Struct = Tables.IsOk() && Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return {};
    }

    // Saved once the field lets go, so a drag writes the file once
    TResult<void> Result;
    Struct->WithNew([&Data, &Result, &DrawGrid, &Application, Struct, bEditing](void* Object)
    {
        Result = FPropertyText::ReadDocument(*Struct, Object, Data.GameSettingsText, MComponentRegistry::GetKey(*Struct));
        if (Result.IsError())
        {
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
            Result = Application.WriteGameSettings(Data.GameSettingsId, *Struct, Object);
        }
    });
    return Result;
}

TResult<FString> FProjectSettings::CreateGameSettings(FProjectSettingsData& Data, MEditor& Editor, int32 Index)
{
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    if (!Types.GetStructs().IsValidIndex(Index))
    {
        return FString();
    }
    const FStructInfo& Struct = *Types.GetStructs()[Index];
    const TResult<FProjectDescriptor> Project = FProjects::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Project);

    // The file, with only its table: every value is its default
    MCommandArguments Arguments;
    Arguments.SetArgument("name", Project->Name);
    Arguments.SetArgument("folder", "Settings");
    Arguments.SetArgument("text", FPropertyText::WriteDocument(Struct, Struct.Defaults, MComponentRegistry::GetKey(Struct)));
    const TOptional<FCommandResult> Created = Editor.RunCommand("asset.create", Arguments);
    return Created.IsSet() ? SetProjectAsset(Data, Editor, EProjectField::GameSettings, FAssetId(Created->Asset))
                           : TResult<FString>(FString());
}
