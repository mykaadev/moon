#include "DetailsPanel/Library/FDetails.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "DetailsPanel/Library/FDetailsSteps.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "SceneEditing/MSceneDocument.h"
#include "PlayChanges/Library/FPlayChanges.h"
#include "Scenes/Library/FScene.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "World/FWorldAssetTypes.h"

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
    if (!Data.Edit.IsSet() || bFieldHeld)
    {
        return;
    }

    // Esc lets go of the field and takes the edit back, for every entity it changed
    if (SUI::IsShortcutPressed("Esc", true))
    {
        FDetailsSteps::CancelEdit(Data, Editor);
    }
    else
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
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Editor.FindViewedAsset());
    return Entry != nullptr ? FString::Format("{}'s details are in the Asset Viewer, beside its preview.", MAssetRegistry::GetDisplayName(*Entry))
                            : FString();
}

FDetailsHeaderView FDetails::GetHeader(MEditor& Editor)
{
    const MEntity Entity = Editor.GetSelection();
    FDetailsHeaderView View;
    View.Icon = FEntityIcons::GetIcon(Entity);
    View.IconColor = FEntityIcons::GetColor(Entity);
    View.Name = FString(Entity.GetName());
    View.bActive = Entity.IsActiveSelf();
    View.ActiveTooltip = FString(Entity.IsActive() || !Entity.IsActiveSelf()
            ? FStringView("An entity that is off is not drawn, nor are its children, and their behaviors do not run")
            : FStringView("On, but a parent is off, so it does not run"));

    // An instance's prefab, and what moves values between the two; a scene changes where it is open, not through its instances
    if (const FPrefabLinkComponent* const Link = Entity.FindComponent<FPrefabLinkComponent>())
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const FAssetEntry* const Prefab = Registry.FindAsset(Link->Prefab);
        const MEntity Root = MPrefabLibrary::FindInstanceRoot(Entity);
        const bool bScene = Prefab != nullptr && Prefab->Type == FWorldAssetTypes::Scene;
        View.bPrefab = true;
        View.PrefabTag = FString(bScene ? FStringView("SCENE") : FStringView("PREFAB"));
        View.PrefabLabel = Prefab != nullptr ? MAssetRegistry::GetDisplayName(*Prefab) : FString("Missing prefab");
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
            .SetArgument("entity", FWorldCommands::GetReference(Entity))
            .SetArgument("active", bActive ? "true" : "false"));
}

void FDetails::RevertToPrefab(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.revert", MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Editor.GetSelection())));
}

TResult<FString> FDetails::ApplyToPrefab(MEditor& Editor)
{
    const TOptional<FCommandResult> Applied = Editor.RunCommand(
        "prefab.apply", MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Editor.GetSelection())));
    return Applied.IsSet() ? Applied->Message : FString();
}

void FDetails::Unpack(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.unpack", MCommandArguments().SetArgument("entity", FWorldCommands::GetReference(Editor.GetSelection())));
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
        if (Property.Name == "bEnabled" && Property.Type == EPropertyType::Bool)
        {
            Block.OnBeforeEdit(FPropertyEdit(Property.Name));
            Property.GetValue<bool>(Block.Component) = bEnabled;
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

void FDetails::AfterEdit(FDetailsData& Data, MEditor& Editor)
{
    // What changed goes to the other selected entities, which then show it as one value; the play world too, which keeps no history
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const MEntity Primary = Editor.GetSelection();
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    for (const FDetailsChangedValue& Change : Data.ChangedNow)
    {
        const FString& Path = Change.Path;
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
                FDetailsSteps::CopyChange(Change, *Own, *Theirs);
            }
        }
        if (Selected.Num() > 1)
        {
            Data.RevealedPaths.AddUnique(Path);
        }

        // With nothing selected the scene's own settings show
        if (Selected.IsEmpty())
        {
            FPlayChanges::Note(Editor, FScene::FindSettings(Editor.GetShownWorld()), Path);
        }
        for (const MEntity Entity : Selected)
        {
            FPlayChanges::Note(Editor, Entity, Path);
        }
    }
    Data.ChangedNow.SetNum(0);

    // A moved entity jumps to its new place instead of sliding there; its behaviors check their new values
    for (const MEntity Entity : Selected)
    {
        MComponentRegistry::ValidateBehaviors(Entity);
        if (FTransformComponent* const Transform = Entity.FindComponentToEdit<FTransformComponent>())
        {
            Transform->bTeleport = true;
        }
    }
    Editor.GetShownWorld().RefreshTransforms();
}

FDetailsManyView FDetails::GetMany(MEditor& Editor)
{
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    TArray<FString> Names;
    for (int32 Index = 0; Index < Selected.Num() && Index < 5; ++Index)
    {
        Names.Add(FString(Selected[Index].GetName()));
    }
    FDetailsManyView View;
    View.Title = FString::Format("{} entities", Selected.Num());
    View.Names = FString::Format("{}{}", FString::Join(Names, ", "), Selected.Num() > 5 ? ", \xE2\x80\xA6" : "");
    return View;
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
    const TArray<FComponentType>& Types = Editor.GetApplication().GetComponentTypes().GetTypes();
    View.Components.RemoveAll([&Selected, &Types](const FDetailsComponentView& Block)
    {
        return !FDetailsSteps::HaveAll(Selected, Types, Block.Struct);
    });
    for (FDetailsComponentView& Block : View.Components)
    {
        // Compared with the defaults; where the others differ, "Multiple Values" until clicked
        Block.Context.Base = nullptr;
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
    if (Data.FolderNameOf != Folder)
    {
        Data.FolderName = Folder;
        Data.FolderNameOf = Folder;
    }
    FDetailsFolderView View;
    View.Name = Data.FolderName;
    View.bCanRename = !Data.FolderName.IsEmpty() && Data.FolderName != Folder && !Editor.IsPlaying();
    return View;
}

void FDetails::RenameFolder(FDetailsData& Data, MEditor& Editor)
{
    const FString Old = Editor.GetSelectedFolder();
    if (Editor.RunCommand("folder.rename", MCommandArguments().SetArgument("folder", Old).SetArgument("name", Data.FolderName)).IsSet())
    {
        Editor.SelectFolder(Data.FolderName);
    }
}

FWorldSettingsView FDetails::GetWorldSettings(MEditor& Editor)
{
    MSceneDocument& Scene = Editor.GetActiveFile();
    const MEntity Settings = FScene::FindSettings(Editor.GetShownWorld());
    const FAssetEntry* const Asset = Editor.FindDocumentAsset(Scene);
    const FString Where = Scene.IsUntitled() ? FString("Not saved yet")
        : Asset != nullptr                   ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetDisplayPath(*Asset)
                                             : Scene.GetName();
    const bool bPlaying = Editor.IsPlaying();
    const FAssetTypeDesc* const SceneType = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(FWorldAssetTypes::Scene);
    FWorldSettingsView View;
    View.Heading = Scene.IsUntitled() ? FString("Untitled scene") : Scene.GetName();
    View.Where = FString::Format("{} \xC2\xB7 {}", Where,
        bPlaying ? FStringView("playing: Stop offers to keep what you change") : FStringView("select an entity to edit it"));
    View.HeadingTone = bPlaying ? EUITone::Warning : EUITone::Normal;
    View.IconColor = SceneType != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), SceneType->Hue) : SUI::GetStyle().Colors.EntityOther;
    View.Settings = Settings;
    return View;
}

FDetailsComponentsView FDetails::GetSettingsComponents(FDetailsData& Data, MEditor& Editor, MEntity Settings)
{
    return FDetailsSteps::BuildComponents(Data, Editor, Settings, false, false);
}
