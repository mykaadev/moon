#include "DetailsPanel.h"

#include "Application/Application.h"
#include "AssetCommands.h"
#include "AssetRegistry.h"
#include "Assets/AssetManager.h"
#include "Editor.h"
#include "Common/UI/EditorMenus.h"
#include "FileSystem/Path.h"
#include "SceneDocument.h"
#include "Platform/PlatformShell.h"
#include "Common/Library/Properties.h"
#include "Common/UI/PropertyGrid.h"
#include "Reflection/PropertyText.h"
#include "UI/UI.h"
#include "UI/UIContext.h"
#include "World/ComponentRegistry.h"
#include "World/Components.h"
#include "World/Scene.h"
#include "World/Prefab.h"
#include "WorldCommands.h"

// The ids of the panels
static constexpr FStringView DetailsPanelId = "Scene.Details";
static constexpr FStringView WorldSettingsPanelId = "Scene.WorldSettings";

SDetailsPanel::SDetailsPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SDetailsPanel::Start()
{
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Register({
        .Id = FString(DetailsPanelId),
        .OldIds = {"Level.Details"},
        .Title = "Details",
        .Group = "Scene",
        .Icon = EUIIcon::Settings,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
    Panels.Register({
        .Id = FString(WorldSettingsPanelId),
        .OldIds = {"Level.WorldSettings"},
        .Title = "World Settings",
        .Group = "Scene",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::RightBottom,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawWorldSettings();
        },
    });
}

void SDetailsPanel::Stop()
{
    MUIPanelRegistry& Panels = Editor.GetApplication().GetUI().GetPanels();
    Panels.Unregister(DetailsPanelId);
    Panels.Unregister(WorldSettingsPanelId);
}

void SDetailsPanel::Draw()
{
    const FEntity Entity = Editor.GetSelection();
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    if (Edit.IsSet() && Edit->Entity != Entity)
    {
        EndEdit();
    }
    if (Selected != RevealedFor)
    {
        RevealedPaths.SetNum(0);
        RevealedFor = Selected;
    }
    EditOthers.SetNum(0);
    if (Editor.IsPlaying())
    {
        SUI::Message(EUITone::Warning, "Playing: changes here are made to the play world, and are gone when Play stops.");
    }
    if (!Entity.IsValid())
    {
        if (!Editor.GetSelectedFolder().IsEmpty())
        {
            DrawFolder(Editor.GetSelectedFolder());
            return;
        }
        SUI::TextWrapped("Select an entity in the Outliner or the viewport.", EUITone::Faint);
        return;
    }

    if (Selected.Num() > 1)
    {
        DrawMany(Selected);
        if (Edit.IsSet() && !SUI::IsAnyItemActive())
        {
            EndEdit();
        }
        return;
    }

    DrawHeader(Entity);
    DrawToolBar(Entity);
    const bool bChanged = DrawComponents(Entity, true);

    // A moved entity jumps to its new place instead of sliding there
    if (bChanged)
    {
        if (FTransformComponent* const Transform = Entity.Find<FTransformComponent>())
        {
            Transform->bTeleport = true;
        }
    }

    SUI::Space(6.0f);
    if (SUI::Button("Delete Entity", EUIButton::Danger, EUIIcon::Delete))
    {
        Editor.DestroySelection();
    }
    SUI::Tooltip("Destroys the entity and its children");

    // An edit ends when no field is held any more
    if (Edit.IsSet() && !SUI::IsAnyItemActive())
    {
        EndEdit();
    }
}

void SDetailsPanel::DrawMany(TArrayView<const FEntity> Selected)
{
    // How many, and which, then the components that every one of them has
    const FEntity Primary = Selected[Selected.Num() - 1];
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    SUI::Icon(EUIIcon::Entity, EUITone::Accent);
    SUI::SameLine();
    SUI::Heading(FString::Format("{} entities", Selected.Num()));
    TArray<FString> Names;
    for (int32 Index = 0; Index < Selected.Num() && Index < 5; ++Index)
    {
        Names.Add(FString(Selected[Index].GetName()));
    }
    SUI::TextInFont(FString::Format("{}{}", FString::Join(Names, ", "), Selected.Num() > 5 ? ", \xE2\x80\xA6" : ""), EUIFont::Small, EUITone::Faint);
    SUI::TextInFont("A change here goes to every one of them, as one step to undo.", EUIFont::Small, EUITone::Faint);
    for (int32 Index = 0; Index + 1 < Selected.Num(); ++Index)
    {
        EditOthers.Add(Selected[Index]);
    }

    for (const FComponentType& Type : Types.GetTypes())
    {
        bool bAllHave = Type.Struct->Name != "FNameComponent";
        for (const FEntity Entity : Selected)
        {
            bAllHave = bAllHave && Type.Find(Entity) != nullptr;
        }
        if (!bAllHave)
        {
            continue;
        }
        void* const Component = Type.Find(Primary);

        // The header: fold and name, with the changed mark when the primary's values differ from the defaults
        const bool bFolded = Folded.Contains(Type.Struct->Name);
        SUI::Separator();
        if (FProperties::CountChanged(*Type.Struct, Component) > 0)
        {
            SUI::MarkRowChanged();
        }
        if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Show its properties" : "Fold it"))
        {
            if (bFolded)
            {
                Folded.Remove(Type.Struct->Name);
            }
            else
            {
                Folded.Add(Type.Struct->Name);
            }
        }
        SUI::SameLine(2.0f);
        SUI::Heading(Type.Struct->DisplayName);
        if (bFolded)
        {
            continue;
        }

        // The primary's values; where the others differ, "Multiple Values" until clicked
        const FString ComponentName = Type.Struct->DisplayName;
        FPropertyGridContext Context{.Assets = &Application.GetAssets().GetRegistry(), .World = &Editor.GetShownWorld(), .Search = Search.View(), .bChangedOnly = bChangedOnly};
        Context.IsMixed = [this, &Types, Primary, Selected, &ComponentName](FStringView Path)
        {
            const FString Full = FString::Format("{}.{}", ComponentName, Path);
            if (RevealedPaths.Contains(Full))
            {
                return false;
            }
            const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(Types, Primary, Full);
            for (const FEntity Other : Selected)
            {
                if (Other == Primary)
                {
                    continue;
                }
                const TResult<FPropertyTarget> Theirs = FWorldCommands::FindProperty(Types, Other, Full);
                if (Own.IsOk() && Theirs.IsOk() && !FReflection::IsEqual(*Own->Property, Own->Object, Theirs->Object))
                {
                    return true;
                }
            }
            return false;
        };
        Context.OnRevealMixed = [this, &ComponentName](FStringView Path)
        {
            RevealedPaths.AddUnique(FString::Format("{}.{}", ComponentName, Path));
        };
        TArray<FString> ChangedNow;
        const FPropertyEditFunction OnBeforeEdit = [this, Primary, &ComponentName, &ChangedNow](const FPropertyEdit& Change)
        {
            const FString Full = FString::Format("{}.{}", ComponentName, Change.Path);
            ChangedNow.AddUnique(Full);
            BeginEdit(Primary, Change.bReset ? FString::Format("Reset {}", Full) : FString::Format("Edit {}", ComponentName));
            if (Edit.IsSet())
            {
                Edit->Changes.Add({.Path = Full, .bReset = Change.bReset, .bFromPrefab = false});
            }
        };
        if (!SPropertyGrid::Draw(Type.Struct->Name, *Type.Struct, Component, Context, OnBeforeEdit))
        {
            continue;
        }

        // What changed goes to the others, which then show it as one value; the play world too, which keeps no history
        for (const FString& Path : ChangedNow)
        {
            const TResult<FPropertyTarget> Own = FWorldCommands::FindProperty(Types, Primary, Path);
            for (const FEntity Other : Selected)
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
            RevealedPaths.AddUnique(Path);
        }
        for (const FEntity Entity : Selected)
        {
            if (FTransformComponent* const Transform = Entity.Find<FTransformComponent>())
            {
                Transform->bTeleport = true;
            }
        }
        Editor.GetShownWorld().RefreshTransforms();
    }

    SUI::Space(6.0f);
    if (SUI::Button(FString::Format("Delete {} Entities", Selected.Num()), EUIButton::Danger, EUIIcon::Delete))
    {
        Editor.DestroySelection();
    }
    SUI::Tooltip("Destroys every selected entity and their children");
}

void SDetailsPanel::DrawHeader(FEntity Entity)
{
    // The kind's icon, the name, and the Active switch
    const bool bCamera = Entity.Has<FCameraComponent>();
    SUI::Icon(bCamera ? EUIIcon::Scene : (Entity.Has<FSpriteComponent>() ? EUIIcon::Sprite : EUIIcon::Entity), EUITone::Accent);
    SUI::SameLine();
    const float SwitchWidth = SUI::MeasureText("Active") + SUI::GetFieldHeight() * 2.0f;
    SUI::SetNextWidth(SUI::GetAvailableSize().X - SwitchWidth - SUI::GetItemSpacing().X);
    FString Name(Entity.GetName());
    if (SUI::TextField("Name", Name, "Name"))
    {
        BeginEdit(Entity, "Rename Entity");
        if (Edit.IsSet())
        {
            Edit->bRenamed = true;
        }
        Entity.Get<FNameComponent>().Name = Name;
    }
    SUI::SameLine();
    bool bActive = Entity.IsActiveSelf();
    if (SUI::Switch("Active", bActive))
    {
        if (Editor.IsPlaying())
        {
            Entity.SetActive(bActive);
        }
        else
        {
            (void)Editor.RunCommand("entity.setActive", FCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("active", bActive ? "true" : "false"));
        }
    }
    SUI::Tooltip(Entity.IsActive() || !Entity.IsActiveSelf() ? "An entity that is off is not drawn, nor are its children, and behaviours that check IsActive leave it alone" : "On, but a parent is off, so it does not run");

    // The id, which can be copied, and where the entity is
    const FString Id = Entity.GetId().IsValid() ? Entity.GetId().ToString() : FString("none: made by the game while it plays");
    SUI::TextInFont("Id", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    SUI::TextInFont(Id, EUIFont::MonoSmall, EUITone::Muted);
    if (Entity.GetId().IsValid())
    {
        SUI::SameLine();
        if (SUI::IconButton(EUIIcon::Copy, "Copy the id"))
        {
            SUI::CopyToClipboard(Id);
            SUI::Notify(EUINotify::Success, "Copied the id.");
        }
    }
    const FStringView WorldName = Editor.IsPlaying() ? "play world" : "edit world";
    const FEntity Parent = Entity.GetParent();
    FString Place = Parent.IsValid() ? FString::Format("Child of {} \xC2\xB7 {}", Parent.GetName(), WorldName) : FString(WorldName);
    if (!Entity.GetFolder().IsEmpty())
    {
        Place = FString::Format("{} \xC2\xB7 in {}", Place, Entity.GetFolder());
    }
    SUI::TextInFont(Place, EUIFont::Small, EUITone::Faint);

    // An instance's prefab, and what moves values between the two
    if (const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>())
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
        const FAssetEntry* const Prefab = Registry.Find(Link->Prefab);
        const FString Reference = FWorldCommands::GetReference(Entity);
        const FEntity Root = MPrefabLibrary::FindInstanceRoot(Entity);
        const bool bScene = Prefab != nullptr && Prefab->Type == EAssetType::Scene;
        SUI::Tag(bScene ? "SCENE" : "PREFAB", EUITone::Prefab);
        SUI::SameLine(6.0f);
        SUI::Text(Prefab != nullptr ? FPath::GetDirectory(FAssetCommands::GetContentPath(*Prefab, Registry)) : FString("Missing prefab"), Prefab != nullptr ? EUITone::Normal : EUITone::Error);
        if (Root != Entity)
        {
            SUI::SameLine(6.0f);
            SUI::TextInFont(FString::Format("part of '{}'", Root.GetName()), EUIFont::Small, EUITone::Faint);
        }
        const SUIDisabledScope Disabled(Editor.IsPlaying() || Prefab == nullptr);
        if (SUI::Button("Select Asset", EUIButton::Ghost) && Prefab != nullptr)
        {
            (void)Editor.RunCommand("content.browse", FCommandArguments().Set("asset", Link->Prefab.ToString()));
        }
        SUI::SameLine(4.0f);
        if (SUI::Button("Revert", EUIButton::Ghost))
        {
            (void)Editor.RunCommand("prefab.revert", FCommandArguments().Set("entity", Reference));
        }
        SUI::Tooltip(bScene ? "Take this entity back to the scene's values; its place stays its own" : "Take this entity back to the prefab's values; its place stays its own");

        // A scene changes where it is open, not through its instances
        if (!bScene)
        {
            SUI::SameLine(4.0f);
            if (SUI::Button("Apply", EUIButton::Secondary))
            {
                if (const TOptional<FCommandResult> Applied = Editor.RunCommand("prefab.apply", FCommandArguments().Set("entity", Reference)))
                {
                    SUI::Notify(EUINotify::Success, Applied->Message);
                }
            }
            SUI::Tooltip("Write this instance's values into the prefab; every other instance follows them where it did not change a value");
        }
        SUI::SameLine(4.0f);
        if (SUI::Button("Unpack", EUIButton::Ghost))
        {
            (void)Editor.RunCommand("prefab.unpack", FCommandArguments().Set("entity", Reference));
        }
        SUI::Tooltip(bScene ? "Make the instance's entities plain entities, which no longer follow the scene; the prefab instances it holds stay instances" : "Make the instance's entities plain entities, which no longer follow the prefab; the instances it holds stay instances");
    }
}

void SDetailsPanel::DrawToolBar(FEntity Entity)
{
    // The search, Changed, and Add with its menu
    const float ChangedWidth = SUI::GetButtonWidth("Changed");
    const float AddWidth = SUI::GetButtonWidth("Add", EUIIcon::Plus);
    SUI::SetNextWidth(SUI::GetAvailableSize().X - ChangedWidth - AddWidth - SUI::GetItemSpacing().X * 2.0f);
    (void)SUI::SearchBox("Properties", Search, "Search properties");
    SUI::SameLine();
    if (SUI::Button("Changed", bChangedOnly ? EUIButton::Outline : EUIButton::Ghost))
    {
        bChangedOnly = !bChangedOnly;
    }
    SUI::Tooltip("Show only the values that differ from their defaults");
    SUI::SameLine();
    DrawAddComponent(Entity);

    // How the markers in code turn into these fields
    if (SUI::Button("How Fields Map \xE2\x80\xBA", EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Details.FieldMap");
    }
    if (SUI::BeginPopupMenu("Details.FieldMap"))
    {
        DrawFieldMap();
        SUI::EndPopupMenu();
    }
}

void SDetailsPanel::DrawFieldMap()
{
    struct FFieldMapRow
    {
        FStringView Code;
        FStringView Field;
    };
    static constexpr FFieldMapRow Rows[] = {
        {"MPROPERTY(EditAnywhere)", "a field that can be edited"},
        {"MPROPERTY(VisibleAnywhere)", "a value behind a lock"},
        {"Transient", "\"not saved\" beside it"},
        {"Category(\"Look\")", "a CATEGORY \xC2\xB7 LOOK header"},
        {"ClampMin and ClampMax", "a slider between them"},
        {"FVector, FVector2", "X, Y, Z fields in red, green, blue"},
        {"FQuat", "roll, pitch and yaw in degrees"},
        {"FColor", "a swatch and its #RRGGBBAA text"},
        {"an enum", "a menu of its values"},
        {"FAssetId", "a menu of the project's assets"},
        {"FEntityRef", "a menu of the scene's entities"},
        {"a struct with MPROPERTY members", "its properties, indented"},
    };
    SUI::SectionLabel("How fields map");
    if (SUI::BeginProperties("FieldMap"))
    {
        for (const FFieldMapRow& Row : Rows)
        {
            SUI::TableRow();
            SUI::TableColumn();
            SUI::TextInFont(Row.Code, EUIFont::MonoSmall, EUITone::Normal);
            SUI::TableColumn();
            SUI::Text(Row.Field, EUITone::Muted);
        }
        SUI::EndProperties();
    }
    SUI::TextInFont("A dot before a label marks a value that differs from its default; the arrow sets it back.", EUIFont::Small, EUITone::Faint);
}

bool SDetailsPanel::DrawComponents(FEntity Entity, bool bRemovable)
{
    MApplication& Application = Editor.GetApplication();
    const MComponentRegistry& Types = Application.GetComponentTypes();
    FPropertyGridContext Context{.Assets = &Application.GetAssets().GetRegistry(), .World = &Editor.GetShownWorld(), .Search = Search.View(), .bChangedOnly = bChangedOnly};
    TArray<FString> Shown;
    bool bChanged = false;
    bool bAnyShown = false;

    // An instance's values compare with its prefab's; its root's place is its own
    const FPrefabLinkComponent* const Link = Entity.Find<FPrefabLinkComponent>();
    const FEntity PrefabSource = Link != nullptr ? Application.GetPrefabs().FindPath(Link->Prefab, Link->Path) : FEntity();
    const bool bInstanceRoot = PrefabSource.IsValid() && Link->Path.IsEmpty();
    for (const FComponentType& Type : Types.GetTypes())
    {
        void* const Component = Type.Find(Entity);
        Shown.Add(Type.Struct->Name);
        if (Component == nullptr || Type.Struct->Name == "FNameComponent")
        {
            continue;
        }
        const bool bFilters = !Search.IsEmpty() || bChangedOnly;
        const bool bNameMatches = !Search.IsEmpty() && Type.Struct->DisplayName.Contains(Search, ECaseSensitivity::Insensitive) && !bChangedOnly;
        FPropertyGridContext ComponentContext = Context;
        ComponentContext.Search = bNameMatches ? FStringView() : Context.Search;
        const bool bRootPlace = bInstanceRoot && Type.Struct == &FReflection::GetStruct<FTransformComponent>();
        ComponentContext.Base = PrefabSource.IsValid() && !bRootPlace ? Type.Find(PrefabSource) : nullptr;
        if (bFilters && !FProperties::HasShown(*Type.Struct, Component, ComponentContext))
        {
            continue;
        }
        bAnyShown = true;

        // The header: fold, name, remove; a component with changed values has the changed mark at its left edge
        const bool bFolded = Folded.Contains(Type.Struct->Name) && !bFilters;
        SUI::Separator();
        if (FProperties::CountChanged(*Type.Struct, Component, ComponentContext.Base) > 0)
        {
            SUI::MarkRowChanged();
        }
        if (SUI::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Show its properties" : "Fold it"))
        {
            const int32 Found = Folded.Find(Type.Struct->Name);
            if (Found != IndexNone)
            {
                Folded.RemoveAt(Found);
            }
            else
            {
                Folded.Add(Type.Struct->Name);
            }
        }
        SUI::SameLine(2.0f);
        SUI::Heading(Type.Struct->DisplayName);
        if (bRemovable)
        {
            SUI::SameLine();
            SUI::AlignRight(SUI::GetFieldHeight());
            if (SUI::IconButton(EUIIcon::Close, FString::Format("Remove {}", Type.Struct->DisplayName)))
            {
                AddOrRemove(Entity, Type, false);
                continue;
            }
        }
        if (bFolded)
        {
            continue;
        }

        // Each change goes into a transaction before it is written; the property's path names it
        const FString ComponentName = Type.Struct->DisplayName;
        ComponentContext.OnContextMenu = [this, Entity, ComponentName](FStringView Path)
        {
            ContextEntity = Entity;
            ContextPath = FString::Format("{}.{}", ComponentName, Path);
            bOpenPropertyMenu = true;
        };
        const bool bFromPrefab = ComponentContext.Base != nullptr;
        const FPropertyEditFunction OnBeforeEdit = [this, Entity, &ComponentName, bFromPrefab](const FPropertyEdit& Change)
        {
            BeginEdit(Entity, Change.bReset ? FString::Format("Reset {}.{}", ComponentName, Change.Path) : FString::Format("Edit {}", ComponentName));
            if (Edit.IsSet())
            {
                Edit->Changes.Add({.Path = FString::Format("{}.{}", ComponentName, Change.Path), .bReset = Change.bReset, .bFromPrefab = bFromPrefab});
            }
        };
        bChanged = SPropertyGrid::Draw(Type.Struct->Name, *Type.Struct, Component, ComponentContext, OnBeforeEdit) || bChanged;
    }
    // A right-clicked label's menu opens here, outside the grids
    if (bOpenPropertyMenu)
    {
        SUI::OpenPopupMenu("Details.Property");
        bOpenPropertyMenu = false;
    }
    if (SUI::BeginPopupMenu("Details.Property"))
    {
        DrawPropertyMenu();
        SUI::EndPopupMenu();
    }
    if (!bAnyShown && (!Search.IsEmpty() || bChangedOnly))
    {
        SUI::Text(bChangedOnly && Search.IsEmpty() ? "Every value is at its default." : "No property matches.", EUITone::Faint);
    }

    // Components that reflection does not describe, by name
    TArray<FString> Others;
    for (const FString& Component : Editor.GetShownWorld().GetComponentNames(Entity))
    {
        // The engine's own bookkeeping, such as the id, the parent and the folder, shows elsewhere in Details
        if (!Shown.Contains(Component) && !Component.Contains("FEntity") && !Component.Contains("FParentComponent"))
        {
            Others.Add(Component);
        }
    }
    if (!Others.IsEmpty() && Search.IsEmpty() && !bChangedOnly)
    {
        SUI::Separator();
        SUI::SectionLabel("Other components");
        for (const FString& Component : Others)
        {
            SUI::TextMono(Component, EUITone::Muted);
        }
        SUI::Tooltip("Mark a component's members with MPROPERTY and register it to show its values here.");
    }
    return bChanged;
}

void SDetailsPanel::DrawFolder(FStringView Folder)
{
    // The folder's name, which renames it for every entity in it, and what it holds
    int32 Count = 0;
    Editor.GetShownWorld().Each<FNameComponent>(
        [&Count, Folder](FEntity Entity, FNameComponent&)
        {
            Count += Entity.GetFolder() == Folder ? 1 : 0;
        });
    if (FolderNameOf != Folder)
    {
        FolderName = FString(Folder);
        FolderNameOf = FString(Folder);
    }
    SUI::Icon(EUIIcon::FolderOpen, EUITone::Warning);
    SUI::SameLine();
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    (void)SUI::TextField("Folder", FolderName, "Folder name");
    SUI::TextInFont(FString::Format("Folder \xC2\xB7 {} {}", Count, Count == 1 ? "entity" : "entities"), EUIFont::Small, EUITone::Faint);
    SUI::Space(4.0f);
    SUI::TextWrapped("Folders only organise the Outliner; they have no transform and are not part of the game.", EUITone::Muted);
    SUI::Space(4.0f);
    const SUIDisabledScope Disabled(FolderName.IsEmpty() || FolderName == Folder || Editor.IsPlaying());
    if (SUI::Button("Rename Folder", EUIButton::Secondary))
    {
        const FString Old(Folder);
        if (Editor.RunCommand("folder.rename", FCommandArguments().Set("folder", Old).Set("name", FolderName)).IsSet())
        {
            Editor.SelectFolder(FolderName);
        }
    }
}

void SDetailsPanel::DrawWorldSettings()
{
    // The open scene, then its settings entity's values
    MSceneDocument& Scene = Editor.GetScene();
    SUI::Heading(Scene.IsUntitled() ? FStringView("Untitled scene") : Scene.GetReference());
    SUI::TextInFont(Scene.IsUntitled() ? FString("Not saved yet: Save Scene as gives it a folder") : FString::Format("Content/{}", Scene.GetReference()), EUIFont::Small, EUITone::Faint);
    if (Editor.IsPlaying())
    {
        SUI::Message(EUITone::Warning, "Playing: these are the play world's settings, and changes are gone when Play stops.");
    }
    MWorld& World = Editor.GetShownWorld();
    const FEntity Settings = FScene::FindSettings(World);
    if (!Settings.IsValid())
    {
        SUI::TextWrapped("The world has no settings.", EUITone::Faint);
        return;
    }
    if (Edit.IsSet() && Edit->Entity != Settings && Editor.GetSelection() != Edit->Entity)
    {
        EndEdit();
    }
    SUI::Space(4.0f);
    const FString SavedSearch = Search;
    const bool bSavedChangedOnly = bChangedOnly;
    Search.Clear();
    bChangedOnly = false;
    (void)DrawComponents(Settings, false);
    Search = SavedSearch;
    bChangedOnly = bSavedChangedOnly;
    SUI::Space(4.0f);
    SUI::TextInFont("Saved with the scene, in its World Settings object.", EUIFont::Small, EUITone::Faint);
    if (Edit.IsSet() && Edit->Entity == Settings && !SUI::IsAnyItemActive())
    {
        EndEdit();
    }
}

void SDetailsPanel::BeginEdit(FEntity Entity, FStringView Title)
{
    // The play world keeps no history
    if (Edit.IsSet() || Editor.IsPlaying())
    {
        return;
    }
    MTransactions& Transactions = Editor.GetTransactions();
    Transactions.Begin(Title, EChangeSource::Editor);
    Transactions.Modify(Entity);
    for (const FEntity Other : EditOthers)
    {
        Transactions.Modify(Other);
    }
    Edit = FDetailsEdit{.Entity = Entity, .Reference = FWorldCommands::GetReference(Entity), .Others = EditOthers};
}

void SDetailsPanel::EndEdit()
{
    // The commands that make the same change, with the values it ended with
    MTransactions& Transactions = Editor.GetTransactions();
    const FDetailsEdit Ended = MoveTemp(Edit.GetValue());
    Edit.Reset();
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
        TArray<FEntity> Edited{Ended.Entity};
        Edited.Append(Ended.Others);
        for (const FEntity Target : Edited)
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

void SDetailsPanel::AddOrRemove(FEntity Entity, const FComponentType& Type, bool bAdd)
{
    // The play world changes at once; the edit world through the command, which can be undone
    if (Editor.IsPlaying())
    {
        if (bAdd)
        {
            Type.Add(Entity);
        }
        else
        {
            Type.Remove(Entity);
        }
        return;
    }
    (void)Editor.RunCommand(bAdd ? "component.add" : "component.remove", FCommandArguments().Set("entity", FWorldCommands::GetReference(Entity)).Set("component", Type.Struct->DisplayName));
}

void SDetailsPanel::DrawAddComponent(FEntity Entity)
{
    // A menu of the registered components that the entity does not have yet; scene settings belong to the scene only
    static constexpr FStringView MenuId = "AddComponent";
    if (SUI::Button("Add", EUIButton::Secondary, EUIIcon::Plus))
    {
        SUI::OpenPopupMenu(MenuId);
    }
    SUI::Tooltip("Add a component");
    if (!SUI::BeginPopupMenu(MenuId))
    {
        return;
    }
    SUI::SectionLabel("Add component");
    for (const FComponentType& Type : Editor.GetApplication().GetComponentTypes().GetTypes())
    {
        if (Type.Find(Entity) == nullptr && Type.Struct->Name != "FSceneSettingsComponent" && SUI::MenuItem(Type.Struct->DisplayName))
        {
            AddOrRemove(Entity, Type, true);
        }
    }
    SUI::EndPopupMenu();
}

void SDetailsPanel::DrawPropertyMenu()
{
    const TResult<FPropertyTarget> Target = FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), ContextEntity, ContextPath);
    if (Target.IsError())
    {
        SUI::Text(Target.GetError().Message, EUITone::Faint);
        return;
    }
    const FPropertyInfo& Property = *Target->Property;
    const void* const Value = Property.GetAddress(Target->Object);
    const bool bStruct = Property.Kind == EPropertyKind::Struct;
    const FString KindName = bStruct ? Property.Struct->DisplayName : (Property.Kind == EPropertyKind::Enum ? Property.Enum->Name : FString(FReflection::GetKindName(Property.Kind)));
    SEditorMenus::Header(FString::Format("{} \xC2\xB7 {}", ContextPath, KindName));

    // Back to the default, which the label names
    const FString Reference = FWorldCommands::GetReference(ContextEntity);
    const bool bDefault = FReflection::IsDefault(*Target->Owner, Property, Target->Object);
    FString DefaultText = bStruct || Target->Owner->Defaults == nullptr ? FString() : FPropertyText::WriteValue(Property, Property.GetAddress(const_cast<void*>(Target->Owner->Defaults)));
    if ((Property.Kind == EPropertyKind::AssetId || Property.Kind == EPropertyKind::EntityRef) && (DefaultText == "\"\"" || DefaultText.Contains("00000000-0000")))
    {
        DefaultText = "None";
    }
    else if (DefaultText.Len() > 24)
    {
        DefaultText = FString::Format("{}\xE2\x80\xA6", DefaultText.Left(24));
    }
    const FString ResetLabel = DefaultText.IsEmpty() ? FString("Reset to Default") : FString::Format("Reset to Default ({})", DefaultText);
    if (bDefault)
    {
        SEditorMenus::Unavailable(ResetLabel, "The value is the default already");
    }
    else
    {
        SEditorMenus::Command(Editor, "property.reset", FCommandArguments().Set("entity", Reference).Set("path", ContextPath), ResetLabel);
    }

    // The value as text, as files and commands write it
    if (!bStruct)
    {
        if (SUI::MenuItem("Copy Value"))
        {
            SUI::CopyToClipboard(FPropertyText::WriteValue(Property, Value));
        }
        const FString Clipboard(SUI::GetClipboard().View().TrimStartAndEnd());
        if (Clipboard.IsEmpty() || !Property.bEditable)
        {
            SEditorMenus::Unavailable("Paste Value", Property.bEditable ? FStringView("The clipboard is empty") : FStringView("The property is read-only"));
        }
        else
        {
            SEditorMenus::Command(Editor, "property.set", FCommandArguments().Set("entity", Reference).Set("path", ContextPath).Set("value", Clipboard), FString::Format("Paste Value ({})", Clipboard.Len() > 24 ? FString::Format("{}\xE2\x80\xA6", Clipboard.Left(24)) : Clipboard));
        }
    }

    // Where it comes from
    SUI::Separator();
    if (SUI::MenuItem("Copy Property Path"))
    {
        SUI::CopyToClipboard(ContextPath);
    }
    SUI::Tooltip("The path that property.set and property.reset take");
    if (Property.SourceFile.IsEmpty())
    {
        SEditorMenus::Unavailable("Show in C++ Source", "This build has no reflection, so it does not know where the member is declared");
    }
    else if (SUI::MenuItem("Show in C++ Source"))
    {
        if (const TResult<void> Opened = FPlatformShell::OpenFile(Property.SourceFile); Opened.IsError())
        {
            SUI::Notify(EUINotify::Warning, Opened.GetError().Message);
        }
        else
        {
            SUI::Notify(EUINotify::Info, FString::Format("{} is declared at line {} of {}.", Property.Name, Property.SourceLine, FPath::GetFileName(Property.SourceFile)));
        }
    }
    if (!Property.SourceFile.IsEmpty())
    {
        SUI::Tooltip(FString::Format("{}:{}", Property.SourceFile, Property.SourceLine));
    }
    SUI::Separator();
    const FPrefabLinkComponent* const Link = ContextEntity.Find<FPrefabLinkComponent>();
    const FEntity Source = Link != nullptr ? Editor.GetApplication().GetPrefabs().FindPath(Link->Prefab, Link->Path) : FEntity();
    const TResult<FPropertyTarget> PrefabValue = Source.IsValid() ? FWorldCommands::FindProperty(Editor.GetApplication().GetComponentTypes(), Source, ContextPath) : TResult<FPropertyTarget>(MakeError("none"));
    if (PrefabValue.IsOk() && !bStruct && !FReflection::IsEqual(Property, Target->Object, PrefabValue->Object))
    {
        SEditorMenus::Command(Editor, "prefab.revert", FCommandArguments().Set("entity", Reference).Set("path", ContextPath), FString::Format("Revert to Prefab Value ({})", FPropertyText::WriteValue(*PrefabValue->Property, PrefabValue->Property->GetAddress(PrefabValue->Object))));
    }
    else
    {
        SEditorMenus::Unavailable("Revert to Prefab Value", Link == nullptr ? FStringView("The entity is not part of a prefab instance") : FStringView("The value is the prefab's already"));
    }
}
