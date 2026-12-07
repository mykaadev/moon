#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"

#include "Application/MApplication.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetRegistry.h"
#include "Audio/MSound.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FAssetThumbnails.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Platform/Library/FPlatformShell.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MTexture.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "Scenes/Library/FScene.h"
#include "Transactions/MTransactions.h"

FMenus::FRunResult FContentBrowserSteps::ViewAsset(MEditor& Editor, const FAssetEntry& Entry)
{
    const TResult<FCommandResult> Result = Editor.GetCommands().Run("asset.view", MCommandArguments().Set("asset", Entry.Id.ToString()), EChangeSource::Editor);
    return Result.IsError() ? FMenus::FRunResult{.Message = Result.GetError().Message, .Kind = EUINotify::Warning} : FMenus::FRunResult{};
}

void FContentBrowserSteps::EditPrefab(MEditor& Editor, const FAssetEntry& Entry)
{
    const FString Reference = FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssetRegistry()));
    (void)Editor.RunCommand("prefab.edit", MCommandArguments().Set("prefab", Reference));
}

FString FContentBrowserSteps::GetFolderOf(MEditor& Editor, const FAssetEntry& Entry)
{
    const FString Path = FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssetRegistry());
    const FString Directory = FPath::GetDirectory(Path);
    return FAssetCommands::IsFolderAsset(Entry.Type) ? FPath::GetDirectory(Directory) : Directory;
}

EUITone FContentBrowserSteps::GetTone(EAssetType Type)
{
    switch (Type)
    {
    case EAssetType::Texture:
        return EUITone::Ok;
    case EAssetType::Font:
        return EUITone::Muted;
    case EAssetType::Data:
        return EUITone::Normal;
    case EAssetType::InputActions:
        return EUITone::Warning;
    case EAssetType::Scene:
    case EAssetType::Sound:
        return EUITone::Accent;
    case EAssetType::Prefab:
        return EUITone::Prefab;
    case EAssetType::Widget:
    case EAssetType::Style:
        return EUITone::Agent;
    case EAssetType::Flipbook:
        return EUITone::Ok;
    case EAssetType::Mesh:
        return EUITone::Normal;
    }
    return EUITone::Muted;
}

FString FContentBrowserSteps::Describe(MEditor& Editor, const FAssetEntry& Entry)
{
    switch (Entry.Type)
    {
    case EAssetType::Texture:
    {
        const TSharedPtr<MTexture> Picture = FAssetThumbnails::FindPicture(Editor.GetThumbnails(), Editor, Entry.Id);
        return Picture.IsValid() ? FString::Format("{:.0f} \xC3\x97 {:.0f} px", Picture->GetSize().X, Picture->GetSize().Y) : FString("an image that cannot be loaded");
    }
    case EAssetType::Font:
        return FString("TrueType font");
    case EAssetType::Data:
        return FString("authored values");
    case EAssetType::InputActions:
        return FString("input contexts, actions and bindings");
    case EAssetType::Widget:
        return FString("a screen of game UI");
    case EAssetType::Style:
        return FString("fonts and colors for game UI");
    case EAssetType::Flipbook:
        return FString("frames of a sprite sheet");
    case EAssetType::Mesh:
        return FString("a 3D model");
    case EAssetType::Sound:
    {
        const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor.GetThumbnails(), Editor, Entry.Id);
        return Sound.IsValid() ? FString::Format("{:.2f} s sound", Sound->GetDuration()) : FString("a sound that cannot be read");
    }
    case EAssetType::Prefab:
    case EAssetType::Scene:
    {
        const TResult<TArray<FString>> Files = FFileSystem::ListFiles(FScene::GetObjectsDirectory(Entry.SourcePath));
        const int32 Count = Files.IsOk() ? Files->Num() : 0;
        return Entry.Type == EAssetType::Prefab ? FString::Format("{} {}", Count, Count == 1 ? "entity" : "entities") : FString::Format("{} object {}", Count, Count == 1 ? "file" : "files");
    }
    }
    return FString();
}

void FContentBrowserSteps::RefreshReferences(FContentBrowserData& Data, MEditor& Editor)
{
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    if (Data.ReferencesOf == Data.Selected && Data.ReferencesAt == Changes && !Data.bInfoPending)
    {
        return;
    }
    Data.ReferencesOf = Data.Selected;
    Data.ReferencesAt = Changes;
    const FAssetCommandContext Context = Editor.GetAssetContext();
    Data.References = FAssetCommands::FindReferences(Data.Selected, Context);
    Data.Dependencies = FAssetCommands::FindDependencies(Data.Selected, Context);
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected);
    Data.Info = Entry != nullptr ? Describe(Editor, *Entry) : FString();
    Data.InfoMore = FString();
    Data.InfoWarnings = FString();
    Data.bInfoPending = false;
    if (Entry != nullptr && Entry->Type == EAssetType::Mesh)
    {
        ReadMeshInfo(Data, Editor, Entry->Id);
    }
}

void FContentBrowserSteps::ReadMeshInfo(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    MAssetLoader& Loader = Editor.GetApplication().GetRenderAssets().GetLoader();
    Loader.RequestMeshData(Id);
    const TSharedPtr<const FMeshData> Mesh = Loader.FindMeshData(Id);
    if (!Mesh.IsValid())
    {
        Data.bInfoPending = Loader.IsLoading(Id);
        Data.Info = Data.bInfoPending ? FString("reading\xE2\x80\xA6") : FString("a 3D model that cannot be read");
        return;
    }

    // The counts on the first line, then what it has of collision, simpler levels and warnings
    const TArray<FString> Lines = FContentBrowser::DescribeMesh(*Mesh);
    Data.Info = Lines[0];
    Data.InfoMore = Lines[1];
    for (const FString& Warning : Mesh->Warnings)
    {
        Data.InfoWarnings += Data.InfoWarnings.IsEmpty() ? Warning : FString::Format("\n{}", Warning);
    }
}

FString FContentBrowserSteps::GroupDigits(int32 Count)
{
    const FString Digits = FString::Format("{}", Count);
    FString Grouped;
    for (int32 Index = 0; Index < Digits.Len(); ++Index)
    {
        if (Index > 0 && (Digits.Len() - Index) % 3 == 0)
        {
            Grouped += ",";
        }
        Grouped += Digits[Index];
    }
    return Grouped;
}

void FContentBrowserSteps::RunOnSelected(FContentBrowserData& Data, MEditor& Editor, FStringView Id, MCommandArguments Arguments)
{
    Arguments.Set("asset", Data.Selected.ToString());
    const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
    Data.bNoteFailed = Result.IsError();
    Data.Note = Result.IsError() ? Result.GetError().Message : Result->Message;
    Data.ReferencesAt = UINT64_MAX;
}

TArray<FContentFolderView> FContentBrowserSteps::GatherFolders(MEditor& Editor)
{
    const TArray<FAssetEntry> Entries = Editor.GetApplication().GetAssetRegistry().GetEntries();
    TArray<FContentFolderView> Folders{{.Path = FString(), .Name = FString("Content"), .Count = Entries.Num()}};
    for (const FAssetEntry& Entry : Entries)
    {
        for (FString Path = GetFolderOf(Editor, Entry); !Path.IsEmpty() && Path != "."; Path = FPath::GetDirectory(Path))
        {
            FContentFolderView* const Existing = Folders.FindByPredicate([&Path](const FContentFolderView& Folder)
            {
                return Folder.Path == Path;
            });
            if (Existing != nullptr)
            {
                ++Existing->Count;
                continue;
            }
            Folders.Add({.Path = Path, .Name = FPath::GetFileName(Path), .Count = 1, .Depth = Path.Split("/", true).Num()});
        }
    }
    Folders.Sort([](const FContentFolderView& Left, const FContentFolderView& Right)
    {
        return Left.Path < Right.Path;
    });
    return Folders;
}

FMenus::FRunResult FContentBrowserSteps::PlaySound(FContentBrowserData& Data, MEditor& Editor, const FAssetEntry& Entry)
{
    MAudio& Audio = Editor.GetApplication().GetAudio();
    Audio.Stop(Data.Hearing);
    const TSharedPtr<MSound> Sound = FAssetThumbnails::FindSound(Editor.GetThumbnails(), Editor, Entry.Id);
    if (!Sound.IsValid())
    {
        return {.Message = FString::Format("{} cannot be read.", FPath::GetFileName(Entry.SourcePath)), .Kind = EUINotify::Warning};
    }
    Data.Hearing = Audio.Play(Sound);
    return {};
}

void FContentBrowserSteps::OpenScene(MEditor& Editor, const FAssetEntry& Entry)
{
    FSceneDialogs::Open(Editor, FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Editor.GetApplication().GetAssetRegistry())));
}

FMenus::FRunResult FContentBrowserSteps::OpenWithSystem(FStringView Path)
{
    if (const TResult<void> Opened = FPlatformShell::OpenFile(Path); Opened.IsError())
    {
        return {.Message = Opened.GetError().Message, .Kind = EUINotify::Warning};
    }
    return {};
}

void FContentBrowserSteps::ResetSelectionState(FContentBrowserData& Data)
{
    Data.bRenaming = false;
    Data.bConfirmingDelete = false;
    Data.Note.Clear();
}

FMenuItem FContentBrowserSteps::Action(FStringView Label, EContentAction Action, bool bEnabled, bool bChecked, FStringView Tooltip)
{
    FMenuItem Item = FMenus::Action(Label, static_cast<int32>(Action), bChecked, bEnabled);
    Item.Tooltip = FString(Tooltip);
    return Item;
}

FStringView FContentBrowserSteps::GetOpenHint(EAssetType Type)
{
    switch (Type)
    {
    case EAssetType::Texture:
        return "Double-click to place it as a sprite, or drag it into the view";
    case EAssetType::Flipbook:
        return "Double-click to place it as a sprite that plays it, or drag it into the view";
    case EAssetType::Scene:
        return "Double-click to open it";
    case EAssetType::Prefab:
        return "Double-click to edit it in a tab of its own, or drag it into the view";
    case EAssetType::Mesh:
        return "Double-click to place it on the ground, or drag it into the view";
    case EAssetType::Sound:
        return "Double-click to hear it";
    default:
        return {};
    }
}

FMenus::FRunResult FContentBrowserSteps::RunAssetAction(FContentBrowserData& Data, MEditor& Editor, EContentAction Action)
{
    const FAssetEntry* const Found = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected);
    const FAssetEntry Entry = Found != nullptr ? *Found : FAssetEntry();
    switch (Action)
    {
    case EContentAction::OpenScene:
        OpenScene(Editor, Entry);
        break;
    case EContentAction::EditPrefab:
        EditPrefab(Editor, Entry);
        break;
    case EContentAction::PlaceInScene:
        if (Entry.Type == EAssetType::Mesh)
        {
            FAssetPlacement::Place(Editor, Entry, Editor.GetViewCenter());
            break;
        }
        (void)Editor.RunCommandInScene("prefab.place", MCommandArguments().Set("prefab", Entry.Id.ToString()));
        break;
    case EContentAction::ViewAsset:
        return ViewAsset(Editor, Entry);
    case EContentAction::PlaySound:
        return PlaySound(Data, Editor, Entry);
    case EContentAction::OpenInApp:
        return OpenWithSystem(Entry.SourcePath);
    case EContentAction::ShowInFolder:
        return OpenWithSystem(FAssetCommands::IsFolderAsset(Entry.Type) ? FPath::GetDirectory(FPath::GetDirectory(Entry.SourcePath)) : FPath::GetDirectory(Entry.SourcePath));
    case EContentAction::Rename:
        FContentBrowser::StartRename(Data, Editor);
        break;
    case EContentAction::Duplicate:
        FContentBrowser::Duplicate(Data, Editor);
        break;
    case EContentAction::ShowReferences:
        Data.ReferencesAt = UINT64_MAX;
        break;
    case EContentAction::CopyId:
        return FContentBrowser::CopyId(Data);
    case EContentAction::Delete:
        FContentBrowser::AskDelete(Data);
        break;
    default:
        break;
    }
    return {};
}

void FContentBrowserSteps::RunViewAction(FContentBrowserData& Data, MEditor& Editor, EContentAction Action, FStringView Value)
{
    MApplication& Application = Editor.GetApplication();
    switch (Action)
    {
    case EContentAction::ToggleFilters:
        Data.bShowFilters = !Data.bShowFilters;
        Application.SetUserSetting(FiltersSetting, Data.bShowFilters ? "true" : "false");
        break;
    case EContentAction::ToggleFilterChip:
        if (const TOptional<EAssetType> Type = FAssetTypes::FromName(Value))
        {
            ToggleFilterChip(Data, Editor, Type.GetValue());
        }
        break;
    case EContentAction::ClearFilters:
        FContentBrowser::ClearFilters(Data);
        break;
    case EContentAction::RowsCompact:
    case EContentAction::RowsComfortable:
        Data.bComfortableRows = Action == EContentAction::RowsComfortable;
        Application.SetUserSetting(RowsSetting, Data.bComfortableRows ? "Comfortable" : "Compact");
        break;
    case EContentAction::TilesSmall:
    case EContentAction::TilesMedium:
    case EContentAction::TilesLarge:
    {
        static constexpr FStringView Names[] = {"Small", "Medium", "Large"};
        const int32 Index = static_cast<int32>(Action) - static_cast<int32>(EContentAction::TilesSmall);
        Data.TileSize = static_cast<EContentTileSize>(Index);
        Application.SetUserSetting(TilesSetting, Names[Index]);
        break;
    }
    default:
        break;
    }
}

void FContentBrowserSteps::ToggleFilterChip(FContentBrowserData& Data, MEditor& Editor, EAssetType Type)
{
    if (Data.FilterChips.Contains(Type))
    {
        Data.FilterChips.Remove(Type);
        Data.TypeFilters.Remove(Type);
    }
    else
    {
        Data.FilterChips.Add(Type);
    }
    TArray<FString> Names;
    for (const EAssetType Kind : ContentTypes)
    {
        if (Data.FilterChips.Contains(Kind))
        {
            Names.Add(FString(FAssetTypes::GetName(Kind)));
        }
    }
    Editor.GetApplication().SetUserSetting(FilterChipsSetting, FString::Join(Names, ","));
}
