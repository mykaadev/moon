#include "DetailsPanel/Library/FDetails.h"

#include "Application/MApplication.h"
#include "Commands/Library/FAssetCommands.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetLoader.h"
#include "Assets/MAssetManager.h"
#include "Common/Library/FAssetThumbnails.h"
#include "Common/Library/FProperties.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "FileSystem/Library/FPath.h"
#include "Platform/Library/FPlatformShell.h"
#include "Reflection/Library/FPropertyText.h"
#include "Scenes/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"
#include "Components/MComponentRegistry.h"
#include "World/MBehavior.h"
#include "Components/Data/Components.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Scenes/Library/FScene.h"
#include "Commands/Library/FWorldCommands.h"

// The steps the public functions share
class FDetailsSteps final
{
public: // Functions
    FDetailsSteps() = delete;

    /** The part names of the mesh Mesh, read in the background the first time; unset while it is being read, empty when it cannot be */
    [[nodiscard]] static TOptional<TArray<FString>> GetMeshParts(MAssetLoader& Loader, const FAssetId& Mesh)
    {
        if (!Loader.FindMeshData(Mesh).IsValid())
        {
            Loader.RequestMeshData(Mesh);
        }
        if (const TSharedPtr<const FMeshData> Data = Loader.FindMeshData(Mesh); Data.IsValid())
        {
            return FMeshes::GetPartNames(*Data);
        }
        return Loader.IsLoading(Mesh) ? TOptional<TArray<FString>>() : TOptional<TArray<FString>>(TArray<FString>());
    }

    /** Opens a transaction for an edit of Entity, with the other entities edited together, unless one is open or the game plays */
    static void BeginEdit(FDetailsData& Data, MEditor& Editor, MEntity Entity, FStringView Title)
    {
        if (Data.Edit.IsSet() || Editor.IsPlaying())
        {
            return;
        }
        MTransactions& Transactions = Editor.GetTransactions();
        Transactions.Begin(Title, EChangeSource::Editor);
        Transactions.Modify(Entity);
        for (const MEntity Other : Data.EditOthers)
        {
            Transactions.Modify(Other);
        }
        Data.Edit = FDetailsEdit{.Entity = Entity, .Reference = FWorldCommands::GetReference(Entity), .Others = Data.EditOthers};
    }

    /** Closes the edit's transaction, with the commands that make the same change, with the values it ended with */
    static void EndEdit(FDetailsData& Data, MEditor& Editor)
    {
        if (!Data.Edit.IsSet())
        {
            return;
        }
        MTransactions& Transactions = Editor.GetTransactions();
        const FDetailsEdit Ended = MoveTemp(Data.Edit.GetValue());
        Data.Edit.Reset();
        if (!Transactions.IsOpen())
        {
            return;
        }
        if (Ended.Entity.IsValid())
        {
            if (Ended.bRenamed)
            {
                Transactions.AddCommand(FString::Format("entity.rename --entity={} --name={}", Ended.Reference, Ended.Entity.GetName()));
            }

            // The same changes on every entity edited together, each with the value it ended with
            TArray<FString> Lines;
            TArray<MEntity> Edited{Ended.Entity};
            Edited.Append(Ended.Others);
            for (const MEntity Target : Edited)
            {
                if (!Target.IsValid())
                {
                    continue;
                }
                const FString Reference = Target == Ended.Entity ? Ended.Reference : FWorldCommands::GetReference(Target);
                for (const FDetailsChange& Change : Ended.Changes)
                {
                    const TResult<FPropertyTarget> Property = FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Target, Change.Path);
                    if (Property.IsError() || Property->Property->Kind == EPropertyKind::Struct)
                    {
                        continue;
                    }
                    const FString Line = Change.bReset ? FString::Format("{} --entity={} --path={}", Change.bFromPrefab ? "prefab.revert" : "property.reset", Reference, Change.Path)
                                                       : FString::Format("property.set --entity={} --path={} --value={}", Reference, Change.Path,
                                                             FPropertyText::WriteValue(*Property->Property, Property->Property->GetAddress(Property->Object)));
                    Lines.AddUnique(Line);
                }
            }
            for (const FString& Line : Lines)
            {
                Transactions.AddCommand(Line);
            }
        }
        Transactions.End();
    }

    /** Adds or removes a component: in the play world at once, in the edit world through the command, which can be undone */
    static void AddOrRemove(MEditor& Editor, MEntity Entity, FStringView Name, bool bAdd)
    {
        if (Editor.IsPlaying())
        {
            const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
            if (const FComponentType* const Type = Types.FindByAnyName(Name); bAdd && Type != nullptr)
            {
                Type->Add(Entity);
            }
            else if (const TOptional<FComponentPart> Part = Types.FindPart(Entity, Name); !bAdd && Part.IsSet())
            {
                MComponentRegistry::RemovePart(Entity, *Part);
            }
            return;
        }
        (void)Editor.RunCommand(bAdd ? "component.add" : "component.remove", MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("component", Name));
    }

    /** The components of Entity as blocks, with the property grid's context and the edit hooks */
    [[nodiscard]] static FDetailsComponentsView BuildComponents(FDetailsData& Data, MEditor& Editor, MEntity Entity, bool bRemovable, bool bFiltered)
    {
        FDetailsComponentsView View;
        MApplication& Application = Editor.GetApplication();
        const MComponentRegistry& Types = Application.GetComponentTypes();
        const FStringView Search = bFiltered ? Data.Search.View() : FStringView();
        const bool bChangedOnly = bFiltered && Data.bChangedOnly;
        const bool bFilters = !Search.IsEmpty() || bChangedOnly;
        TArray<FString> Shown;

        // An instance's values compare with its prefab's; its root's place is its own
        const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
        const MEntity PrefabSource = Link != nullptr ? Application.GetPrefabs().FindPath(Link->Prefab, Link->Path) : MEntity();
        const bool bInstanceRoot = PrefabSource.IsValid() && Link->Path.IsEmpty();
        // One block for each component, then each behavior in the order they run
        for (const FComponentType& Type : Types.GetTypes())
        {
            Shown.Add(Type.Struct->Name);
        }
        for (const FComponentPart& Part : Types.GetParts(Entity))
        {
            const FComponentType& Type = *Part.Type;
            void* const Component = Part.Object;
            const MBehavior* const Behavior = Part.Behavior;
            if (Type.Struct == &FReflection::GetStruct<FNameComponent>())
            {
                continue;
            }
            const FString DisplayName = MComponentRegistry::GetDisplayName(Part);
            const bool bNameMatches = !Search.IsEmpty() && DisplayName.Contains(Search, ECaseSensitivity::Insensitive) && !bChangedOnly;
            const bool bRootPlace = bInstanceRoot && Type.Struct == &FReflection::GetStruct<FTransformComponent>();
            FDetailsComponentView Block{.Key = Part.Key, .DisplayName = DisplayName, .bRemovable = bRemovable, .Struct = Type.Struct, .Component = Component};
            Block.Context = {.Assets = &Application.GetAssets().GetRegistry(), .World = &Editor.GetShownWorld(), .Types = &Types, .Search = bNameMatches ? FStringView() : Search, .bChangedOnly = bChangedOnly};
            Block.Context.DescribeAsset = [&Editor](const FAssetEntry& Asset) { return FAssetThumbnails::Describe(Editor.GetThumbnails(), Editor, Asset); };
            Block.Context.GetMeshParts = [&Application](const FAssetId& Mesh) { return FDetailsSteps::GetMeshParts(Application.GetAssets().GetLoader(), Mesh); };
            const TOptional<FComponentPart> BasePart = PrefabSource.IsValid() && !bRootPlace ? Types.FindPart(PrefabSource, Part.Key) : TOptional<FComponentPart>();
            Block.Context.Base = BasePart.IsSet() ? BasePart->Object : nullptr;
            if (Behavior != nullptr)
            {
                // A behavior's switch shows in its header, not among its values
                Block.bBehavior = true;
                Block.bEnabled = Behavior->IsEnabled();
                Block.EnabledTooltip = FString(Block.bEnabled ? FStringView("On: it runs while its entity is active. Switch it off to stop it") : FStringView("Off: it does not run. Switch it on to run it"));
                Block.Context.HiddenProperty = "bEnabled";
            }
            if (bFilters && !FProperties::HasShown(*Type.Struct, Component, Block.Context))
            {
                continue;
            }
            Block.bChanged = FProperties::CountChanged(*Type.Struct, Component, Block.Context.Base) > 0;
            Block.bFolded = Data.Folded.Contains(Part.Key) && !bFilters;
            Block.RemoveTooltip = FString::Format("Remove {}", DisplayName);

            // A right-clicked label opens the property's menu; each change goes into a transaction before it is written
            const FString ComponentName = Part.Index > 0 ? Part.Key : Type.Struct->DisplayName;
            Block.Context.OnContextMenu = [&Data, Entity, ComponentName](FStringView Path)
            {
                Data.ContextEntity = Entity;
                Data.ContextPath = FString::Format("{}.{}", ComponentName, Path);
                Data.bOpenPropertyMenu = true;
            };
            const bool bFromPrefab = Block.Context.Base != nullptr;
            Block.OnBeforeEdit = [&Data, &Editor, Entity, ComponentName, bFromPrefab](const FPropertyEdit& Change)
            {
                const FString Full = FString::Format("{}.{}", ComponentName, Change.Path);
                Data.ChangedNow.AddUnique(Full);

                // The grid writes the values itself, so the world hears of the change here, in play too
                Entity.MarkChanged();
                for (const MEntity Other : Data.EditOthers)
                {
                    Other.MarkChanged();
                }
                BeginEdit(Data, Editor, Entity, Change.bReset ? FString::Format("Reset {}", Full) : FString::Format("Edit {}", ComponentName));
                if (Data.Edit.IsSet())
                {
                    Data.Edit->Changes.Add({.Path = Full, .bReset = Change.bReset, .bFromPrefab = bFromPrefab});
                }
            };
            View.Components.Add(MoveTemp(Block));
        }
        if (View.Components.IsEmpty() && bFilters)
        {
            View.NoMatchText = bChangedOnly && Search.IsEmpty() ? FString("Every value is at its default.") : FString("No property matches.");
        }

        // Components that reflection does not describe, by name; the engine's own bookkeeping shows elsewhere, and the behaviors show as their own blocks
        if (!bFilters)
        {
            for (const FString& Name : Editor.GetShownWorld().GetComponentNames(Entity))
            {
                if (!Shown.Contains(Name) && !Name.Contains("MEntity") && !Name.Contains("FParentComponent") && !Name.Contains("FBehaviorListComponent") && !Name.Contains("FEntityIdComponent"))
                {
                    View.Others.Add(Name);
                }
            }
        }
        return View;
    }

    /** The entity the property menu is about, its property, and the prefab's value of it */
    [[nodiscard]] static TResult<FPropertyTarget> FindContext(const FDetailsData& Data, MEditor& Editor)
    {
        return FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Data.ContextEntity, Data.ContextPath);
    }

    /** Text cut to 24 characters, with an ellipsis */
    [[nodiscard]] static FString Shorten(FStringView Text)
    {
        return Text.Len() > 24 ? FString::Format("{}\xE2\x80\xA6", Text.Left(24)) : FString(Text);
    }
};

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
    if (!Editor.GetSelection().IsValid())
    {
        return Editor.GetSelectedFolder().IsEmpty() ? EDetailsPage::Nothing : EDetailsPage::Folder;
    }
    return Editor.GetSelectedEntities().Num() > 1 ? EDetailsPage::Many : EDetailsPage::One;
}

FStringView FDetails::GetPlayingBanner(MEditor& Editor)
{
    return Editor.IsPlaying() ? FStringView("Playing: changes here are made to the play world, and are gone when Play stops.") : FStringView();
}

FDetailsHeaderView FDetails::GetHeader(MEditor& Editor)
{
    const MEntity Entity = Editor.GetSelection();
    FDetailsHeaderView View;
    View.Icon = Entity.Has<FCameraComponent>() ? EUIIcon::Scene : (Entity.Has<FSpriteComponent>() ? EUIIcon::Sprite : EUIIcon::Entity);
    View.Name = FString(Entity.GetName());
    View.bActive = Entity.IsActiveSelf();
    View.ActiveTooltip = FString(Entity.IsActive() || !Entity.IsActiveSelf() ? FStringView("An entity that is off is not drawn, nor are its children, and their behaviors do not run")
                                                                             : FStringView("On, but a parent is off, so it does not run"));
    View.bHasId = Entity.GetId().IsValid();
    View.IdText = View.bHasId ? Entity.GetId().ToString() : FString("none: made by the game while it plays");

    // Where the entity is: its parent, its world and its folder
    const FStringView WorldName = Editor.IsPlaying() ? "play world" : (Editor.GetScene().IsPrefab() ? "prefab" : "edit world");
    const MEntity Parent = Entity.GetParent();
    View.Place = Parent.IsValid() ? FString::Format("Child of {} \xC2\xB7 {}", Parent.GetName(), WorldName) : FString(WorldName);
    if (!Entity.GetFolder().IsEmpty())
    {
        View.Place = FString::Format("{} \xC2\xB7 in {}", View.Place, Entity.GetFolder());
    }

    // An instance's prefab, and what moves values between the two; a scene changes where it is open, not through its instances
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
        const FAssetEntry* const Prefab = Registry.Find(Link->Prefab);
        const MEntity Root = MPrefabLibrary::FindInstanceRoot(Entity);
        const bool bScene = Prefab != nullptr && Prefab->Type == EAssetType::Scene;
        View.bPrefab = true;
        View.PrefabTag = FString(bScene ? FStringView("SCENE") : FStringView("PREFAB"));
        View.PrefabLabel = Prefab != nullptr ? FPath::GetDirectory(FAssetCommands::GetContentPath(*Prefab, Registry)) : FString("Missing prefab");
        View.bPrefabMissing = Prefab == nullptr;
        View.PartOf = Root != Entity ? FString::Format("part of '{}'", Root.GetName()) : FString();
        View.bCanUsePrefab = !Editor.IsPlaying() && Prefab != nullptr;
        View.bCanApply = !bScene;
        View.RevertTooltip = FString(bScene ? FStringView("Take this entity back to the scene's values; its place stays its own") : FStringView("Take this entity back to the prefab's values; its place stays its own"));
        View.UnpackTooltip = FString(bScene ? FStringView("Make the instance's entities plain entities, which no longer follow the scene; the prefab instances it holds stay instances")
                                            : FStringView("Make the instance's entities plain entities, which no longer follow the prefab; the instances it holds stay instances"));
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
    Entity.Edit<FNameComponent>().Name = FString(Name);
}

void FDetails::SetActive(MEditor& Editor, bool bActive)
{
    const MEntity Entity = Editor.GetSelection();
    if (Editor.IsPlaying())
    {
        Entity.SetActive(bActive);
        return;
    }
    (void)Editor.RunCommand("entity.setActive", MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("active", bActive ? "true" : "false"));
}

FMenus::FRunResult FDetails::CopyId(MEditor& Editor)
{
    SUI::CopyToClipboard(Editor.GetSelection().GetId().ToString());
    return {.Message = FString("Copied the id."), .Kind = EUINotify::Success};
}

void FDetails::SelectPrefabAsset(MEditor& Editor)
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

FMenus::FRunResult FDetails::ApplyToPrefab(MEditor& Editor)
{
    if (const TOptional<FCommandResult> Applied = Editor.RunCommand("prefab.apply", MCommandArguments().Set("entity", FWorldCommands::GetReference(Editor.GetSelection()))))
    {
        return {.Message = Applied->Message, .Kind = EUINotify::Success};
    }
    return {};
}

void FDetails::Unpack(MEditor& Editor)
{
    (void)Editor.RunCommand("prefab.unpack", MCommandArguments().Set("entity", FWorldCommands::GetReference(Editor.GetSelection())));
}

TArray<FMenuItem> FDetails::BuildAddMenu(MEditor& Editor)
{
    // The components the entity does not have yet, then every behavior, which an entity can have more than one of; never scene settings
    const MEntity Entity = Editor.GetSelection();
    TArray<FMenuItem> Items;
    for (const bool bBehaviors : {false, true})
    {
        bool bSectionAdded = false;
        for (const FComponentType& Type : Editor.GetApplication().GetComponentTypes().GetTypes())
        {
            if (Type.bBehavior != bBehaviors || (!Type.bBehavior && Type.Find(Entity) != nullptr) || Type.bSceneSettings)
            {
                continue;
            }
            if (!bSectionAdded)
            {
                Items.Add(FMenus::Section(bBehaviors ? "Behaviors" : "Components"));
                bSectionAdded = true;
            }
            Items.Add(FMenus::Action(Type.Struct->DisplayName, static_cast<int32>(EDetailsAction::AddComponent), false, true, Type.Struct->DisplayName));
        }
    }
    return Items;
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
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    for (int32 Index = View.Components.Num() - 1; Index >= 0; --Index)
    {
        FDetailsComponentView& Block = View.Components[Index];
        const bool bAllHave = !Selected.ContainsByPredicate([&Block, &Types](MEntity Entity)
        {
            const FComponentType* const Type = Types.GetTypes().FindByPredicate([&Block](const FComponentType& Candidate) { return Candidate.Struct == Block.Struct; });
            return Type == nullptr || Type->Find(Entity) == nullptr;
        });
        if (!bAllHave)
        {
            View.Components.RemoveAt(Index);
            continue;
        }

        // Compared with the defaults; where the others differ, "Multiple Values" until clicked
        Block.Context.Base = nullptr;
        Block.bChanged = FProperties::CountChanged(*Block.Struct, Block.Component) > 0;
        const FString ComponentName = Block.DisplayName;
        Block.Context.IsMixed = [&Data, &Editor, ComponentName](FStringView Path)
        {
            const FString Full = FString::Format("{}.{}", ComponentName, Path);
            if (Data.RevealedPaths.Contains(Full))
            {
                return false;
            }
            const MComponentRegistry& Registry = Editor.GetApplication().GetComponentTypes();
            const MEntity Main = Editor.GetSelection();
            const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(Registry, Main, Full);
            for (const MEntity Other : Editor.GetSelectedEntities())
            {
                if (Other == Main)
                {
                    continue;
                }
                const TResult<FPropertyTarget> Theirs = FWorldCommands::FindProperty(Registry, Other, Full);
                if (Own.IsOk() && Theirs.IsOk() && !FReflection::IsEqual(*Own->Property, Own->Object, Theirs->Object))
                {
                    return true;
                }
            }
            return false;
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
        .CountLine = FString::Format("Folder \xC2\xB7 {} {}", Count, Count == 1 ? "entity" : "entities"),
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
    MSceneDocument& Scene = Editor.GetScene();
    const MEntity Settings = FScene::FindSettings(Editor.GetShownWorld());
    if (Data.Edit.IsSet() && Data.Edit->Entity != Settings && Editor.GetSelection() != Data.Edit->Entity)
    {
        FDetailsSteps::EndEdit(Data, Editor);
    }
    return {
        .Heading = Scene.IsUntitled() ? FString("Untitled scene") : FString(Scene.GetReference()),
        .Where = Scene.IsUntitled() ? FString("Not saved yet: Save Scene as gives it a folder") : FString::Format("Content/{}", Scene.GetReference()),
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

bool FDetails::TakePropertyMenuRequest(FDetailsData& Data)
{
    const bool bOpen = Data.bOpenPropertyMenu;
    Data.bOpenPropertyMenu = false;
    return bOpen;
}

TArray<FMenuItem> FDetails::BuildPropertyMenu(const FDetailsData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor);
    if (Target.IsError())
    {
        Items.Add(FMenus::Note(Target.GetError().Message));
        return Items;
    }
    const FPropertyInfo& Property = *Target->Property;
    const bool bStruct = Property.Kind == EPropertyKind::Struct;
    const FString KindName = bStruct ? Property.Struct->DisplayName : (Property.Kind == EPropertyKind::Enum ? Property.Enum->Name : FString(FReflection::GetKindName(Property.Kind)));
    Items.Add(FMenus::Header(FString::Format("{} \xC2\xB7 {}", Data.ContextPath, KindName)));

    // Back to the default, which the label names
    const FString Reference = FWorldCommands::GetReference(Data.ContextEntity);
    FString DefaultText = bStruct || Target->Owner == nullptr || Target->Owner->Defaults == nullptr ? FString() : FPropertyText::WriteValue(Property, Property.GetAddress(const_cast<void*>(Target->Owner->Defaults)));
    if ((Property.Kind == EPropertyKind::AssetId || Property.Kind == EPropertyKind::EntityRef) && (DefaultText == "\"\"" || DefaultText.Contains("00000000-0000")))
    {
        DefaultText = "None";
    }
    DefaultText = FDetailsSteps::Shorten(DefaultText);
    const FString ResetLabel = DefaultText.IsEmpty() ? FString("Reset to Default") : FString::Format("Reset to Default ({})", DefaultText);
    if (Target->Owner == nullptr || FReflection::IsDefault(*Target->Owner, Property, Target->Object))
    {
        Items.Add(FMenus::Unavailable(ResetLabel, Target->Owner == nullptr ? FStringView("An element of a list has no default") : FStringView("The value is the default already")));
    }
    else
    {
        Items.Add(FMenus::Command(Editor, "property.reset", MCommandArguments().Set("entity", Reference).Set("path", Data.ContextPath), ResetLabel));
    }

    // The value as text, as files and commands write it
    if (!bStruct)
    {
        Items.Add(FMenus::Action("Copy Value", static_cast<int32>(EDetailsAction::CopyValue)));
        const FString Clipboard(SUI::GetClipboard().View().TrimStartAndEnd());
        if (Clipboard.IsEmpty() || !Property.bEditable)
        {
            Items.Add(FMenus::Unavailable("Paste Value", Property.bEditable ? FStringView("The clipboard is empty") : FStringView("The property is read-only")));
        }
        else
        {
            Items.Add(FMenus::Command(Editor, "property.set", MCommandArguments().Set("entity", Reference).Set("path", Data.ContextPath).Set("value", Clipboard), FString::Format("Paste Value ({})", FDetailsSteps::Shorten(Clipboard))));
        }
    }

    // Where it comes from
    Items.Add(FMenus::Separator());
    FMenuItem CopyPath = FMenus::Action("Copy Property Path", static_cast<int32>(EDetailsAction::CopyPath));
    CopyPath.Tooltip = "The path that property.set and property.reset take";
    Items.Add(MoveTemp(CopyPath));
    if (Property.SourceFile.IsEmpty())
    {
        Items.Add(FMenus::Unavailable("Show in C++ Source", "This build has no reflection, so it does not know where the member is declared"));
    }
    else
    {
        FMenuItem Source = FMenus::Action("Show in C++ Source", static_cast<int32>(EDetailsAction::ShowSource));
        Source.Tooltip = FString::Format("{}:{}", Property.SourceFile, Property.SourceLine);
        Items.Add(MoveTemp(Source));
    }

    // The prefab's value, when it differs
    Items.Add(FMenus::Separator());
    const FPrefabLinkComponent* const Link = Data.ContextEntity.Find<FPrefabLinkComponent>();
    const MEntity Source = Link != nullptr ? Editor.GetApplication().GetPrefabs().FindPath(Link->Prefab, Link->Path) : MEntity();
    const TResult<FPropertyTarget> PrefabValue = Source.IsValid() ? FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Source, Data.ContextPath) : TResult<FPropertyTarget>(MakeError("none"));
    if (PrefabValue.IsOk() && !bStruct && !FReflection::IsEqual(Property, Target->Object, PrefabValue->Object))
    {
        Items.Add(FMenus::Command(Editor, "prefab.revert", MCommandArguments().Set("entity", Reference).Set("path", Data.ContextPath),
            FString::Format("Revert to Prefab Value ({})", FPropertyText::WriteValue(*PrefabValue->Property, PrefabValue->Property->GetAddress(PrefabValue->Object)))));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Revert to Prefab Value", Link == nullptr ? FStringView("The entity is not part of a prefab instance") : FStringView("The value is the prefab's already")));
    }
    return Items;
}

FMenus::FRunResult FDetails::RunMenuItem(FDetailsData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind != EMenuItemKind::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EDetailsAction>(Item.Action))
    {
    case EDetailsAction::AddComponent:
        FDetailsSteps::AddOrRemove(Editor, Editor.GetSelection(), Item.Value, true);
        break;
    case EDetailsAction::CopyValue:
        if (const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor); Target.IsOk())
        {
            SUI::CopyToClipboard(FPropertyText::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object)));
        }
        break;
    case EDetailsAction::CopyPath:
        SUI::CopyToClipboard(Data.ContextPath);
        break;
    case EDetailsAction::ShowSource:
        if (const TResult<FPropertyTarget> Target = FDetailsSteps::FindContext(Data, Editor); Target.IsOk())
        {
            const FPropertyInfo& Property = *Target->Property;
            if (const TResult<void> Opened = FPlatformShell::OpenFile(Property.SourceFile); Opened.IsError())
            {
                return {.Message = Opened.GetError().Message, .Kind = EUINotify::Warning};
            }
            return {.Message = FString::Format("{} is declared at line {} of {}.", Property.Name, Property.SourceLine, FPath::GetFileName(Property.SourceFile)), .Kind = EUINotify::Info};
        }
        break;
    }
    return {};
}
