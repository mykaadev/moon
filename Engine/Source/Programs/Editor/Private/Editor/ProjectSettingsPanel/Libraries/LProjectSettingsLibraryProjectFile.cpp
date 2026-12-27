#include "Assets/Types/FAssetsAssetTypes.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "Input/Types/FInputAssetTypes.h"
#include "Projects/Libraries/LProjectsLibrary.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Types/FWorldAssetTypes.h"

FProjectFileView LProjectSettingsLibrary::GetProjectFile(MEditor& Editor)
{
    FProjectFileView View;
    const FString File = Editor.GetProjectFile();
    const TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(File);
    if (Loaded.IsError())
    {
        View.Error = Loaded.GetError().Message;
        return View;
    }
    View.Name = Loaded->Name;
    View.Title = Loaded->Title;
    const FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    View.Icon = LPropertiesLibrary::DescribeAssetField(Loaded->Icon, Context);
    View.Version = Loaded->Version;
    View.Description = Loaded->Description;
    View.bPacked = Loaded->bPacked;
    View.bEncrypted = Loaded->bEncrypted;
    View.StartupScene = LPropertiesLibrary::DescribeAssetField(Loaded->StartupScene, Context);
    const FPropertyPickerView Scenes = LPropertiesLibrary::DescribeAssets(FWorldAssetTypes::Scene, Loaded->StartupScene, Context);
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
    View.InputActions = LPropertiesLibrary::DescribeAssetField(Loaded->InputActions, Context);
    View.GameSettings = LPropertiesLibrary::DescribeAssetField(Loaded->GameSettings, Context);
    if (!Loaded->GameSettings.IsValid())
    {
        for (const FStructInfo* const Struct : Editor.GetApplication().GetComponentTypes().GetStructs())
        {
            View.CreatableSettings.Add(Struct->DisplayName);
        }
    }
    return View;
}

FName LProjectSettingsLibrary::GetAssetType(EProjectField Field)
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

FPropertyPickerView LProjectSettingsLibrary::DescribeProjectAssets(MEditor& Editor, EProjectField Field)
{
    const TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
    if (Loaded.IsError())
    {
        return FPropertyPickerView();
    }
    const FPropertyGridContext Context = LEditorFieldsLibrary::MakeContext(Editor);
    switch (Field)
    {
    case EProjectField::Icon:
        return LPropertiesLibrary::DescribeAssets(GetAssetType(Field), Loaded->Icon, Context);
    case EProjectField::StartupScene:
        return LPropertiesLibrary::DescribeAssets(GetAssetType(Field), Loaded->StartupScene, Context);
    case EProjectField::InputActions:
        return LPropertiesLibrary::DescribeAssets(GetAssetType(Field), Loaded->InputActions, Context);
    case EProjectField::GameSettings:
        return LPropertiesLibrary::DescribeAssets(GetAssetType(Field), Loaded->GameSettings, Context);
    case EProjectField::Title:
    case EProjectField::Version:
    case EProjectField::Description:
        break;
    }
    return FPropertyPickerView();
}

TResult<FString> LProjectSettingsLibrary::SetProjectField(MEditor& Editor, EProjectField Field, FStringView Text)
{
    TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Loaded);
    FString& Value = Field == EProjectField::Title ? Loaded->Title : (Field == EProjectField::Version ? Loaded->Version : Loaded->Description);
    Value = FString(Text);
    return LProjectSettingsStepsLibrary::SaveProject(Editor, Loaded.GetValue());
}

TResult<FString> LProjectSettingsLibrary::SetPacking(MEditor& Editor, bool bPacked, bool bEncrypted)
{
    TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Loaded);
    Loaded->bPacked = bPacked;
    Loaded->bEncrypted = bPacked && bEncrypted;
    return LProjectSettingsStepsLibrary::SaveProject(Editor, Loaded.GetValue());
}

TResult<FString> LProjectSettingsLibrary::SetSharedScene(MEditor& Editor, FAssetId Scene, bool bShared)
{
    TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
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
    return LProjectSettingsStepsLibrary::SaveProject(Editor, Loaded.GetValue());
}

TResult<FString> LProjectSettingsLibrary::SetProjectAsset(FProjectSettingsData& Data, MEditor& Editor, EProjectField Field, FAssetId Id)
{
    TResult<FProjectDescriptor> Loaded = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Loaded);
    if (Field == EProjectField::StartupScene || Field == EProjectField::Icon)
    {
        (Field == EProjectField::Icon ? Loaded->Icon : Loaded->StartupScene) = Id;
        return LProjectSettingsStepsLibrary::SaveProject(Editor, Loaded.GetValue());
    }

    // The input actions and the game settings take effect at once: the next Play reads the new file
    if (Field == EProjectField::InputActions)
    {
        Loaded->InputActions = Id;
        Editor.GetApplication().SetProjectInputActions(Id);
        return LProjectSettingsStepsLibrary::SaveProject(Editor, Loaded.GetValue());
    }
    Loaded->GameSettings = Id;
    Editor.GetApplication().SetGameSettings(Id);
    Data.GameSettingsId = FAssetId();
    return LProjectSettingsStepsLibrary::SaveProject(Editor, Loaded.GetValue());
}

TResult<void> LProjectSettingsLibrary::EditGameSettings(FProjectSettingsData& Data, MEditor& Editor, bool bEditing,
    const TFunction<bool(const FStructInfo& Struct, void* Object)>& DrawGrid)
{
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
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
                Data.GameSettingsText = LPropertyTextLibrary::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
            }
        });
        ENGINE_RETURN_IF_ERROR(Read);
        Data.GameSettingsId = Project->GameSettings;
    }
    const TResult<TArray<FString>> Tables = LPropertyTextLibrary::GetTableNames(Data.GameSettingsText);
    const FStructInfo* const Struct = Tables.IsOk() && Tables->Num() == 1 ? Types.FindStruct((*Tables)[0]) : nullptr;
    if (Struct == nullptr)
    {
        return {};
    }

    // Saved once the field lets go, so a drag writes the file once
    TResult<void> Result;
    Struct->WithNew([&Data, &Result, &DrawGrid, &Application, Struct, bEditing](void* Object)
    {
        Result = LPropertyTextLibrary::ReadDocument(*Struct, Object, Data.GameSettingsText, MComponentRegistry::GetKey(*Struct));
        if (Result.IsError())
        {
            return;
        }
        if (DrawGrid(*Struct, Object))
        {
            Data.GameSettingsText = LPropertyTextLibrary::WriteDocument(*Struct, Object, MComponentRegistry::GetKey(*Struct));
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

TResult<FString> LProjectSettingsLibrary::CreateGameSettings(FProjectSettingsData& Data, MEditor& Editor, int32 Index)
{
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    if (!Types.GetStructs().IsValidIndex(Index))
    {
        return FString();
    }
    const FStructInfo& Struct = *Types.GetStructs()[Index];
    const TResult<FProjectDescriptor> Project = LProjectsLibrary::LoadDescriptor(Editor.GetProjectFile());
    ENGINE_RETURN_IF_ERROR(Project);

    // The file, with only its table: every value is its default
    FCommandArguments Arguments;
    Arguments.SetArgument("name", Project->Name);
    Arguments.SetArgument("folder", "Settings");
    Arguments.SetArgument("text", LPropertyTextLibrary::WriteDocument(Struct, Struct.Defaults, MComponentRegistry::GetKey(Struct)));
    const TOptional<FCommandResult> Created = Editor.RunCommand("asset.create", Arguments);
    return Created.IsSet() ? SetProjectAsset(Data, Editor, EProjectField::GameSettings, FAssetId(Created->Asset))
                           : TResult<FString>(FString());
}
