#include "DetailsPanel/Library/FDetails.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FProperties.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "DetailsPanel/Library/FDetailsSteps.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "UI/Widgets/SUI.h"

void FDetails::BeginFrame(FDetailsData& Data, MEditor& Editor)
{
    const MEntity Entity = Editor.GetSelection();
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const MEntity Settings = FScene::FindSettings(Editor.GetShownWorld());
    if (Data.Edit.IsSet() && Data.Edit->Entity != Entity && Data.Edit->Entity != Settings)
    {
        FDetailsSteps::EndEdit(Data, Editor);
    }
    if (Selected != Data.RevealedFor)
    {
        Data.RevealedPaths.SetNum(0);
        Data.RevealedFor = Selected;
    }
    Data.EditOthers.SetNum(0);
}

void FDetails::EndFrame(FDetailsData& Data, MEditor& Editor, bool bFieldHeld)
{
    if (Data.Edit.IsSet() && !bFieldHeld)
    {
        FDetailsSteps::EndEdit(Data, Editor);
    }
}

EDetailsPage FDetails::GetPage(MEditor& Editor)
{
    if (Editor.FindViewedAsset().IsValid())
    {
        return EDetailsPage::Asset;
    }
    if (!Editor.GetSelection().IsValid())
    {
        return Editor.GetSelectedFolder().IsEmpty() ? EDetailsPage::Nothing : EDetailsPage::Folder;
    }
    return Editor.GetSelectedEntities().Num() > 1 ? EDetailsPage::Many : EDetailsPage::One;
}

FString FDetails::GetViewedAssetText(MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Editor.FindViewedAsset());
    return Entry != nullptr ? FString::Format("{}'s details are in the Asset Viewer, beside its preview.", FPath::GetBaseFileName(Entry->SourcePath))
                            : FString();
}

FStringView FDetails::GetPlayingBanner(MEditor& Editor)
{
    return Editor.IsPlaying()
        ? FStringView("Playing: changes here are made to the play world, and are gone when Play stops.")
        : FStringView();
}

FDetailsHeaderView FDetails::GetHeader(MEditor& Editor)
{
    const MEntity Entity = Editor.GetSelection();
    FDetailsHeaderView View;
    View.Icon = Entity.Has<FCameraComponent>() ? EUIIcon::Scene : (Entity.Has<FSpriteComponent>() ? EUIIcon::Sprite : EUIIcon::Entity);
    View.Name = FString(Entity.GetName());
    View.bActive = Entity.IsActiveSelf();
    View.ActiveTooltip = FString(Entity.IsActive() || !Entity.IsActiveSelf()
            ? FStringView("An entity that is off is not drawn, nor are its children, and their behaviors do not run")
            : FStringView("On, but a parent is off, so it does not run"));
    View.bHasId = Entity.GetId().IsValid();
    View.IdText = View.bHasId ? Entity.GetId().ToString() : FString("none: made by the game while it plays");

    // Where the entity is: its parent, its world and its folder
    const FStringView WorldName = Editor.IsPlaying() ? "play world" : (Editor.GetActiveFile().IsPrefab() ? "prefab" : "edit world");
    const MEntity Parent = Entity.GetParent();
    View.Place = Parent.IsValid() ? FString::Format("Child of {} \xC2\xB7 {}", Parent.GetName(), WorldName) : FString(WorldName);
    if (!Entity.GetFolder().IsEmpty())
    {
        View.Place = FString::Format("{} \xC2\xB7 in {}", View.Place, Entity.GetFolder());
    }

    // An instance's prefab, and what moves values between the two; a scene changes where it is open, not through its instances
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetAssetRegistry();
        const FAssetEntry* const Prefab = Registry.Find(Link->Prefab);
        const MEntity Root = MPrefabLibrary::FindInstanceRoot(Entity);
        const bool bScene = Prefab != nullptr && Prefab->Type == EAssetType::Scene;
        View.bPrefab = true;
        View.PrefabTag = FString(bScene ? FStringView("SCENE") : FStringView("PREFAB"));
        View.PrefabLabel = Prefab != nullptr ? FPath::GetDirectory(FAssetCommands::GetContentPath(*Prefab, Registry))
                                             : FString("Missing prefab");
        View.bPrefabMissing = Prefab == nullptr;
        View.PartOf = Root != Entity ? FString::Format("part of '{}'", Root.GetName()) : FString();
        View.bCanUsePrefab = !Editor.IsPlaying() && Prefab != nullptr;
        View.bCanApply = !bScene;
        View.RevertTooltip =
            FString(bScene ? FStringView("Take this entity back to the scene's values; its place stays its own")
                           : FStringView("Take this entity back to the prefab's values; its place stays its own"));
        View.UnpackTooltip =
            FString(bScene ? FStringView("Make the instance's entities plain entities, which no longer follow the "
                                         "scene; the prefab instances it holds stay instances")
                           : FStringView("Make the instance's entities plain entities, which no longer follow the "
                                         "prefab; the instances it holds stay instances"));
    }
    return View;
}

void FDetails::Rename(FDetailsData& Data, MEditor& Editor, FStringView Name)
{
    const MEntity Entity = Editor.GetSelection();
    FDetailsSteps::BeginEdit(Data, Editor, Entity, "Rename Entity");
    if (Data.Edit.IsSet())
    {
        Data.Edit->bRenamed = true;
    }
    Entity.SetName(Name);
}

void FDetails::SetActive(MEditor& Editor, bool bActive)
{
    const MEntity Entity = Editor.GetSelection();
    if (Editor.IsPlaying())
    {
        Entity.SetActive(bActive);
        return;
    }
    (void)Editor.RunCommand("entity.setActive",
        MCommandArguments()
            .Set("entity", FWorldCommands::GetReference(Entity))
            .Set("active", bActive ? "true" : "false"));
}

FRunResult FDetails::CopyId(MEditor& Editor)
{
    SUI::CopyToClipboard(Editor.GetSelection().GetId().ToString());
    return {.Message = FString("Copied the id."), .Kind = EUINotify::Success};
}

void FDetails::BrowseToPrefab(MEditor& Editor)
{
    if (const FPrefabLinkComponent* const Link = Editor.GetSelection().Find<FPrefabLinkComponent>())
    {
        (void)Editor.RunCommand("content.browse", MCommandArguments().Set("asset", Link->Prefab.ToString()));
    }
}

void FDetails::RevertToPrefab(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.revert", MCommandArguments().Set("entity", FWorldCommands::GetReference(Editor.GetSelection())));
}

FRunResult FDetails::ApplyToPrefab(MEditor& Editor)
{
    if (const TOptional<FCommandResult> Applied = Editor.RunCommand(
            "prefab.apply", MCommandArguments().Set("entity", FWorldCommands::GetReference(Editor.GetSelection()))))
    {
        return {.Message = Applied->Message, .Kind = EUINotify::Success};
    }
    return {};
}

void FDetails::Unpack(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.unpack", MCommandArguments().Set("entity", FWorldCommands::GetReference(Editor.GetSelection())));
}

FDetailsComponentsView FDetails::GetComponents(FDetailsData& Data, MEditor& Editor)
{
    return FDetailsSteps::BuildComponents(Data, Editor, Editor.GetSelection(), true, true);
}

void FDetails::SetBehaviorEnabled(FDetailsData& Data, MEditor& Editor, const FDetailsComponentView& Block, bool bEnabled)
{
    // The switch edits the bEnabled property, as any value is edited
    for (const FPropertyInfo& Property : Block.Struct->Properties)
    {
        if (Property.Name == "bEnabled" && Property.Kind == EPropertyKind::Bool)
        {
            Block.OnBeforeEdit(FPropertyEdit{.Path = Property.Name});
            Property.Get<bool>(Block.Component) = bEnabled;
            AfterEdit(Data, Editor);
            return;
        }
    }
}

void FDetails::ToggleFolded(FDetailsData& Data, FStringView Key)
{
    if (Data.Folded.Remove(FString(Key)) == 0)
    {
        Data.Folded.Add(FString(Key));
    }
}

void FDetails::RemoveComponent(MEditor& Editor, const FDetailsComponentView& View)
{
    FDetailsSteps::AddOrRemove(Editor, Editor.GetSelection(), View.Key, false);
}

void FDetails::AfterEdit(FDetailsData& Data, MEditor& Editor)
{
    // What changed goes to the other selected entities, which then show it as one value; the play world too, which keeps no history
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const MEntity Primary = Editor.GetSelection();
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    for (const FString& Path : Data.ChangedNow)
    {
        const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(Types, Primary, Path);
        for (const MEntity Other : Selected)
        {
            if (Other == Primary)
            {
                continue;
            }
            const TResult<FPropertyTarget> Theirs = FWorldCommands::FindProperty(Types, Other, Path);
            if (Own.IsOk() && Theirs.IsOk())
            {
                FReflection::Copy(*Own->Property, Theirs->Object, Own->Object);
            }
        }
        if (Selected.Num() > 1)
        {
            Data.RevealedPaths.AddUnique(Path);
        }
    }
    Data.ChangedNow.SetNum(0);

    // A moved entity jumps to its new place instead of sliding there; its behaviors check their new values
    for (const MEntity Entity : Selected)
    {
        MComponentRegistry::Validate(Entity);
        if (FTransformComponent* const Transform = Entity.FindToEdit<FTransformComponent>())
        {
            Transform->bTeleport = true;
        }
    }
    Editor.GetShownWorld().RefreshTransforms();
}

void FDetails::DeleteSelection(MEditor& Editor)
{
    Editor.DestroySelection();
}

FDetailsManyView FDetails::GetMany(MEditor& Editor)
{
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    TArray<FString> Names;
    for (int32 Index = 0; Index < Selected.Num() && Index < 5; ++Index)
    {
        Names.Add(FString(Selected[Index].GetName()));
    }
    return {
        .Title = FString::Format("{} entities", Selected.Num()),
        .Names = FString::Format("{}{}", FString::Join(Names, ", "), Selected.Num() > 5 ? ", \xE2\x80\xA6" : ""),
        .DeleteLabel = FString::Format("Delete {} Entities", Selected.Num()),
    };
}

FDetailsComponentsView FDetails::GetSharedComponents(FDetailsData& Data, MEditor& Editor)
{
    // The primary's components that every selected entity has; an edit takes the others in
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const MEntity Primary = Editor.GetSelection();
    for (const MEntity Entity : Selected)
    {
        if (Entity != Primary)
        {
            Data.EditOthers.Add(Entity);
        }
    }
    FDetailsComponentsView View = FDetailsSteps::BuildComponents(Data, Editor, Primary, false, true);
    View.Others.SetNum(0);
    const TArray<FComponentType>& Types = Editor.GetApplication().GetComponentTypes().GetTypes();
    View.Components.RemoveAll([&Selected, &Types](const FDetailsComponentView& Block)
    {
        return !FDetailsSteps::HaveAll(Selected, Types, Block.Struct);
    });
    for (FDetailsComponentView& Block : View.Components)
    {
        // Compared with the defaults; where the others differ, "Multiple Values" until clicked
        Block.Context.Base = nullptr;
        Block.bChanged = FProperties::CountChanged(*Block.Struct, Block.Component) > 0;
        const FString ComponentName = Block.DisplayName;
        Block.Context.IsMixed = [&Data, &Editor, ComponentName](FStringView Path)
        {
            return FDetailsSteps::IsMixed(Data, Editor, FString::Format("{}.{}", ComponentName, Path));
        };
        Block.Context.OnRevealMixed = [&Data, ComponentName](FStringView Path)
        {
            Data.RevealedPaths.AddUnique(FString::Format("{}.{}", ComponentName, Path));
        };
    }
    return View;
}

FDetailsFolderView FDetails::GetFolder(FDetailsData& Data, MEditor& Editor)
{
    const FString Folder = Editor.GetSelectedFolder();
    int32 Count = 0;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Count, &Folder](MEntity Entity, const FNameComponent&)
    {
        Count += Entity.GetFolder() == Folder ? 1 : 0;
    });
    if (Data.FolderNameOf != Folder)
    {
        Data.FolderName = Folder;
        Data.FolderNameOf = Folder;
    }
    return {
        .Name = Data.FolderName,
        .CountLine = FString::Format("Folder \xC2\xB7 {}", FString::FormatCount(Count, "entity", "entities")),
        .bCanRename = !Data.FolderName.IsEmpty() && Data.FolderName != Folder && !Editor.IsPlaying(),
    };
}

void FDetails::RenameFolder(FDetailsData& Data, MEditor& Editor)
{
    const FString Old = Editor.GetSelectedFolder();
    if (Editor.RunCommand("folder.rename", MCommandArguments().Set("folder", Old).Set("name", Data.FolderName)).IsSet())
    {
        Editor.SelectFolder(Data.FolderName);
    }
}

FWorldSettingsView FDetails::GetWorldSettings(FDetailsData& Data, MEditor& Editor)
{
    MSceneDocument& Scene = Editor.GetActiveFile();
    const MEntity Settings = FScene::FindSettings(Editor.GetShownWorld());
    if (Data.Edit.IsSet() && Data.Edit->Entity != Settings && Editor.GetSelection() != Data.Edit->Entity)
    {
        FDetailsSteps::EndEdit(Data, Editor);
    }
    return {
        .Heading = Scene.IsUntitled() ? FString("Untitled scene") : FString(Scene.GetReference()),
        .Where = Scene.IsUntitled() ? FString("Not saved yet: Save Scene as gives it a folder")
                                    : FString::Format("Content/{}", Scene.GetReference()),
        .bPlaying = Editor.IsPlaying(),
        .Settings = Settings,
    };
}

FDetailsComponentsView FDetails::GetSettingsComponents(FDetailsData& Data, MEditor& Editor, MEntity Settings)
{
    return FDetailsSteps::BuildComponents(Data, Editor, Settings, false, false);
}

void FDetails::EndSettingsFrame(FDetailsData& Data, MEditor& Editor, MEntity Settings, bool bFieldHeld)
{
    if (Data.Edit.IsSet() && Data.Edit->Entity == Settings && !bFieldHeld)
    {
        FDetailsSteps::EndEdit(Data, Editor);
    }
}
