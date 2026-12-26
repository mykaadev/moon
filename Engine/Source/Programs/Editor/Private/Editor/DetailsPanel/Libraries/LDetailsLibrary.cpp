#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Editor/Common/Libraries/LEntityEditsLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsStepsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Properties/Libraries/LPropertyChangesLibrary.h"
#include "EditorFramework/Properties/Objects/MMixedValues.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

void LDetailsLibrary::BeginFrame(FDetailsData& Data, MEditor& Editor)
{
    const FEntity Entity = Editor.GetSelection();
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const FEntity Settings = LSceneLibrary::FindSettings(Editor.GetShownWorld());
    if (Data.Edit.IsSet() && Data.Edit->Entity != Entity && Data.Edit->Entity != Settings)
    {
        LEntityEditsLibrary::End(Data.Edit, Editor);
    }
    if (Selected != Data.RevealedFor)
    {
        Data.RevealedPaths.SetNum(0);
        Data.RevealedFor = Selected;
    }
    Data.EditOthers.SetNum(0);
}

void LDetailsLibrary::EndFrame(FDetailsData& Data, MEditor& Editor, bool bFieldHeld)
{
    LEntityEditsLibrary::EndFrame(Data.Edit, Editor, bFieldHeld);
}

EDetailsPage LDetailsLibrary::GetPage(MEditor& Editor)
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

FString LDetailsLibrary::GetViewedAssetText(MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Editor.FindViewedAsset());
    return Entry != nullptr ? FString::Format("{}'s details are in its tab, beside its preview.", MAssetRegistry::GetDisplayName(*Entry))
                            : FString();
}

FDetailsHeaderView LDetailsLibrary::GetHeader(MEditor& Editor)
{
    const FEntity Entity = Editor.GetSelection();
    FDetailsHeaderView View;
    View.Icon = LEntityIconsLibrary::GetIcon(Entity);
    View.IconColor = LEntityIconsLibrary::GetColor(Entity);
    View.Name = FString(Entity.GetName());
    View.bActive = Entity.IsActiveSelf();
    View.ActiveTooltip = FString(Entity.IsActive() || !Entity.IsActiveSelf()
            ? FStringView("An entity that is off is not drawn, nor are its children, and their behaviors do not run")
            : FStringView("On, but a parent is off, so it does not run"));

    // An instance's prefab, and what moves values between the two
    if (const CPrefabLinkComponent* const Link = Entity.FindComponent<CPrefabLinkComponent>())
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const FAssetEntry* const Prefab = Registry.FindAsset(Link->Prefab);
        const FEntity Root = SPrefabLibrarySubsystem::FindInstanceRoot(Entity);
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

void LDetailsLibrary::Rename(MEditor& Editor, FStringView Name)
{
    const FEntity Entity = Editor.GetSelection();
    if (Editor.IsPlaying())
    {
        Entity.SetName(Name);
        return;
    }
    (void)Editor.RunCommand("entity.rename",
        FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity)).SetArgument("name", Name));
}

void LDetailsLibrary::RevertToPrefab(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.revert", FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Editor.GetSelection())));
}

TResult<FString> LDetailsLibrary::ApplyToPrefab(MEditor& Editor)
{
    const TOptional<FCommandResult> Applied = Editor.RunCommand(
        "prefab.apply", FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Editor.GetSelection())));
    return Applied.IsSet() ? Applied->Message : FString();
}

void LDetailsLibrary::Unpack(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.unpack", FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Editor.GetSelection())));
}

FDetailsComponentsView LDetailsLibrary::GetComponents(FDetailsData& Data, MEditor& Editor)
{
    return LDetailsStepsLibrary::BuildComponents(Data, Editor, Editor.GetSelection(), true, true);
}

void LDetailsLibrary::SetBehaviorEnabled(FDetailsData& Data, MEditor& Editor, const FDetailsComponentView& Block, bool bEnabled)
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

void LDetailsLibrary::ToggleFolded(FDetailsData& Data, FStringView Key)
{
    if (Data.Folded.Remove(FString(Key)) == 0)
    {
        Data.Folded.Add(FString(Key));
    }
}

void LDetailsLibrary::AfterEdit(FDetailsData& Data, MEditor& Editor)
{
    // What changed goes to the other selected entities
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const FEntity Primary = Editor.GetSelection();
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    for (const FPropertyChange& Change : Data.ChangedNow)
    {
        const FString& Path = Change.Path;
        const TResult<FPropertyTarget> Own = LEntityPropertiesLibrary::Find(Types, Primary, Path);
        for (const FEntity Other : Selected)
        {
            if (Other == Primary)
            {
                continue;
            }
            const TResult<FPropertyTarget> Theirs = LEntityPropertiesLibrary::Find(Types, Other, Path);
            if (Own.IsOk() && Theirs.IsOk())
            {
                LPropertyChangesLibrary::Copy(Change, *Own, *Theirs);
            }
        }
        if (Change.bReset)
        {
            // All have the default now, so an undo shows "Multiple Values" again
            Data.RevealedPaths.Remove(Path);
        }
        else if (Selected.Num() > 1)
        {
            Data.RevealedPaths.AddUnique(Path);
        }
    }
    Data.ChangedNow.SetNum(0);

    // A moved entity jumps to its new place instead of sliding there
    for (const FEntity Entity : Selected)
    {
        MComponentRegistry::ValidateBehaviors(Entity);
        if (CTransformComponent* const Transform = Entity.FindComponentToEdit<CTransformComponent>())
        {
            Transform->bTeleport = true;
        }
    }
    Editor.GetShownWorld().RefreshTransforms();
}

FDetailsManyView LDetailsLibrary::GetMany(MEditor& Editor)
{
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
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

FDetailsComponentsView LDetailsLibrary::GetSharedComponents(FDetailsData& Data, MEditor& Editor)
{
    // The primary's components that every selected entity has; an edit takes the others in
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const FEntity Primary = Editor.GetSelection();
    for (const FEntity Entity : Selected)
    {
        if (Entity != Primary)
        {
            Data.EditOthers.Add(Entity);
        }
    }
    FDetailsComponentsView View = LDetailsStepsLibrary::BuildComponents(Data, Editor, Primary, false, true);
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    View.Components.RemoveAll([&Selected, &Types](const FDetailsComponentView& Block)
    {
        return !LDetailsStepsLibrary::HaveAll(Selected, Types.GetTypes(), Block.Struct);
    });
    for (FDetailsComponentView& Block : View.Components)
    {
        // Where the others differ, "Multiple Values" until clicked. A folded block never asks, so its values are not compared
        const TSharedPtr<MMixedValues> Mixed = MakeShared<MMixedValues>(*Block.Struct, Block.Component,
            [&Data, &Types, &Struct = *Block.Struct, Key = Block.Key]()
        {
            return LDetailsStepsLibrary::FindOthers(Data, Types, Struct, Key);
        });
        MMixedValues::SetHooks(Block.Context, Mixed, Block.PathName, Data.RevealedPaths);
        Block.OnBeforeEdit = [Mixed, OnBeforeEdit = MoveTemp(Block.OnBeforeEdit)](const FPropertyEdit& Edit)
        {
            Mixed->Forget();
            OnBeforeEdit(Edit);
        };
    }
    return View;
}

TResult<void> LDetailsLibrary::CheckFolderName(FStringView Name)
{
    return Name.TrimStartAndEnd().IsEmpty() ? MakeError("A folder needs a name.") : TResult<void>();
}

void LDetailsLibrary::RenameFolder(MEditor& Editor, FStringView Name)
{
    const FString Folder = Editor.GetSelectedFolder();
    if (Editor.RunCommand("folder.rename", FCommandArguments().SetArgument("folder", Folder).SetArgument("name", Name)).IsSet())
    {
        Editor.SelectFolder(Name.TrimStartAndEnd());
    }
}
FWorldSettingsView LDetailsLibrary::GetWorldSettings(MEditor& Editor)
{
    MSceneDocument& Scene = Editor.GetActiveFile();
    const FEntity Settings = LSceneLibrary::FindSettings(Editor.GetShownWorld());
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
    View.IconColor = SceneType != nullptr ? LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), SceneType->Hue) : LUILibrary::GetStyle().Colors.EntityOther;
    View.Settings = Settings;
    return View;
}

FDetailsComponentsView LDetailsLibrary::GetSettingsComponents(FDetailsData& Data, MEditor& Editor, FEntity Settings)
{
    return LDetailsStepsLibrary::BuildComponents(Data, Editor, Settings, false, false);
}
