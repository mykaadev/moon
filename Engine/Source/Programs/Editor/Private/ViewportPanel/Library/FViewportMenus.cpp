#include "ViewportPanel/Library/FViewportMenus.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/Library/FRenderViews.h"
#include "SceneEditing/MSceneDocument.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportCommands.h"
#include "ViewportPanel/Library/FViewportGizmo.h"

// The view modes the bar offers, in its order
static constexpr FStringView BarModes[] = {FRenderViews::LitMode, "unlit", FRenderViews::WireframeMode, "lighting", "complexity"};

// A thing the viewport shows or hides
struct FViewportShownThing
{
    // Its name in the setting, such as "CameraFrames"
    FStringView Name;

    // Its label in the Show menu
    FStringView Label;

    // The flag that shows it
    bool FViewportData::* Flag;
};

// The shown things, in the Show menu's order
static constexpr FViewportShownThing ShownThings[] = {
    {"Grid", "Grid", &FViewportData::bShowGrid},
    {"Sprites", "Sprites", &FViewportData::bShowSprites},
    {"Icons", "Icons", &FViewportData::bShowIcons},
    {"CameraFrames", "Camera frames", &FViewportData::bShowCameraFrames},
    {"Bounds", "Bounds", &FViewportData::bShowBounds},
};

// A layout of the Layout menu
struct FViewportLayoutChoice
{
    // The layout
    EViewportLayout Layout;

    // Its label in the menu
    FStringView Label;

    // Its pane count, as view.layout takes it
    FStringView Panes;
};

// The layouts, in the menu's order
static constexpr FViewportLayoutChoice LayoutChoices[] = {
    {EViewportLayout::One, "One Pane", "1"},
    {EViewportLayout::Two, "Two Panes", "2"},
    {EViewportLayout::Four, "Four Panes", "4"},
};

// An entity that Place Here makes
struct FViewportPlaceChoice
{
    // Its label in the menu
    FStringView Label;

    // The new entity's name
    FStringView Name;

    // The component it gets
    FStringView Component;

    // Its rotation as a quaternion's text, or empty for none
    FStringView Rotation;
};

// The entities Place Here makes, before the lights
static constexpr FViewportPlaceChoice PlaceEntities[] = {
    {"Sprite", "Sprite", "Sprite", {}},
    {"Camera", "Camera", "Camera", {}},
};

// The lights Place Here makes
static constexpr FViewportPlaceChoice PlaceLights[] = {
    {"Directional Light", "Sun", "DirectionalLight", "[0, 0.4226, 0, 0.9063]"},
    {"Sky Light", "Sky", "SkyLight", {}},
    {"Point Light", "Lamp", "PointLight", {}},
    {"Spot Light", "Spot", "SpotLight", "[0, 0.7071, 0, 0.7071]"},
};

void FViewportMenus::LoadShown(FViewportData& Data, MEditor& Editor)
{
    Data.ShowSetting = Editor.GetApplication().GetSettings().Register<FString>(
        {.Name = "editor.ViewportShow",
            .Description = "What the editor's viewport shows: Grid, Sprites, Icons, CameraFrames, Bounds"},
        FString("Grid,Sprites,Icons,CameraFrames,Bounds"));
    const FString& Shown = Data.ShowSetting.Get();
    for (const FViewportShownThing& Thing : ShownThings)
    {
        Data.*Thing.Flag = Shown.Contains(Thing.Name);
    }
}

FStringView FViewportMenus::GetMode(MEditor& Editor)
{
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    return Debug != nullptr ? Debug->GetMode() : FStringView();
}

bool FViewportMenus::SetMode(MEditor& Editor, FStringView Mode)
{
    MDebugDraw* const Debug = Editor.GetDebugDraw();
    const FDebugCategory* const Category = Debug != nullptr ? Debug->FindCategory(Mode) : nullptr;
    if (Category == nullptr || !Category->bMode)
    {
        return false;
    }
    Debug->SetShown(Category->Name, true);
    return true;
}

TArray<const FDebugCategory*> FViewportMenus::GetBarModes(MEditor& Editor)
{
    TArray<const FDebugCategory*> Modes;
    if (const MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        for (const FStringView Name : BarModes)
        {
            if (const FDebugCategory* const Category = Debug->FindCategory(Name); Category != nullptr && Category->bMode)
            {
                Modes.Add(Category);
            }
        }
    }
    return Modes;
}

bool FViewportMenus::IsCollisionShown(MEditor& Editor)
{
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    return Debug != nullptr && (Debug->IsShown(FPhysics2DDebug::Colliders) || Debug->IsShown(FPhysics2DDebug::Bodies));
}

void FViewportMenus::ToggleCollision(MEditor& Editor)
{
    if (MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        // Still colliders, moving bodies and triggers together
        const bool bShow = !IsCollisionShown(Editor);
        for (const FStringView Category : {FPhysics2DDebug::Colliders, FPhysics2DDebug::Bodies, FPhysics2DDebug::Triggers})
        {
            Debug->SetShown(Category, bShow);
        }
    }
}

TArray<FMenuItem> FViewportMenus::BuildLayoutMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const FViewportLayoutChoice& Choice : LayoutChoices)
    {
        FMenuItem Item = FMenus::Command(Editor, "view.layout", MCommandArguments().Set("panes", Choice.Panes), Choice.Label);
        Item.bChecked = Data.Layout == Choice.Layout;
        Items.Add(MoveTemp(Item));
    }
    return Items;
}

TArray<FMenuItem> FViewportMenus::BuildShowMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const FViewportShownThing& Thing : ShownThings)
    {
        Items.Add(FMenus::Action(Thing.Label, EViewportAction::ToggleShow, Data.*Thing.Flag, true, Thing.Name));
    }
    AddDebugItems(Items, Editor);
    return Items;
}

void FViewportMenus::AddDebugItems(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        return;
    }

    // The view modes, then the debug drawing, by group: a mode is chosen, the rest switch, the same as the console's show
    FString Group;
    for (const FDebugCategory& Category : Debug->GetCategories())
    {
        if (Category.Group != Group)
        {
            Group = Category.Group;
            Items.Add(FMenus::Header(Group));
        }
        FMenuItem Item = Category.bMode
            ? FMenus::Command(Editor, "view.mode", MCommandArguments().Set("mode", Category.Name), Category.Label)
            : FMenus::Action(Category.Label, EViewportAction::ToggleDebug, false, true, Category.Name);
        Item.bChecked = Debug->IsShown(Category.Name);
        Item.Tooltip = FString::Format("show {}", Category.Name);
        Items.Add(MoveTemp(Item));
    }
}

TArray<FMenuItem> FViewportMenus::BuildContextMenu(const FViewportData& Data, MEditor& Editor)
{
    // Where, and what is selected
    TArray<FMenuItem> Items;
    const MEntity Selected = Editor.GetSelection();
    const FVector Point = Data.ContextPoint;
    const int32 SelectedCount = Editor.GetSelectedEntities().Num();
    const FString What = SelectedCount > 1
        ? FString::Format("{} selected", SelectedCount)
        : (Selected.IsValid() ? FString(Selected.GetName()) : FString("nothing selected"));
    Items.Add(FMenus::Header(FString::Format("At {:.0f}, {:.0f} \xC2\xB7 {}", Point.X, Point.Y, What)));

    AddPlaceItems(Items, Editor, FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Point.X, Point.Y, Point.Z));
    Items.Add(FMenus::Separator());
    AddTransformItems(Items, Editor, Selected);
    Items.Add(FMenus::Separator());
    AddFolderItems(Items, Data, Editor, Selected);
    Items.Add(FMenus::Separator());
    AddViewItems(Items, Data, Editor, Selected);
    MCommandArguments Subject;
    Subject.Set("location", FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Point.X, Point.Y, Point.Z));
    if (Selected.IsValid())
    {
        Subject.Set("entity", FWorldCommands::GetReference(Selected));
    }
    FMenus::AddExtensions(Items, Editor, "Viewport.Context", Subject);
    return Items;
}

void FViewportMenus::AddPlaceItems(TArray<FMenuItem>& Items, MEditor& Editor, const FString& At)
{
    const auto MakeItem = [&Editor, &At](const FViewportPlaceChoice& Choice)
    {
        TArray<FString> Lines{FString::Format("entity.create --name={} --location={}", Choice.Name, At),
            FString::Format("component.add --component={}", Choice.Component)};
        if (!Choice.Rotation.IsEmpty())
        {
            Lines.Add(FString::Format("property.set --path=Transform.Local.Rotation --value={}", Choice.Rotation));
        }
        return FMenus::Lines(Editor, "entity.create", Choice.Label, Lines);
    };

    Items.Add(FMenus::SubmenuBegin("Place Here", !Editor.IsPlaying()));
    const FString Empty[] = {FString::Format("entity.create --location={}", At)};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Empty Entity", Empty));
    for (const FViewportPlaceChoice& Choice : PlaceEntities)
    {
        Items.Add(MakeItem(Choice));
    }
    Items.Add(FMenus::SubmenuBegin("Light"));
    for (const FViewportPlaceChoice& Choice : PlaceLights)
    {
        Items.Add(MakeItem(Choice));
    }
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::SubmenuBegin("Prefab"));
    FMenus::AddPrefabs(Items, Editor, FString::Format("--location={}", At));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::SubmenuEnd());
}

void FViewportMenus::AddTransformItems(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Selected)
{
    Items.Add(FMenus::Command(Editor, "view.snapToFloor"));
    const FTransformComponent* const Transform = Selected.IsValid() ? Selected.Find<FTransformComponent>() : nullptr;
    if (Transform == nullptr)
    {
        Items.Add(FMenus::Unavailable("Align to Grid", "Select an entity with a transform first"));
        Items.Add(FMenus::Unavailable("Reset Rotation", "Select an entity with a transform first"));
        return;
    }
    const FString Reference = FWorldCommands::GetReference(Selected);
    const FVector Location = Transform->Local.Location;
    const auto Snap = [](float Value)
    {
        return FMath::Round(Value / FViewportGizmo::SnapLocation) * FViewportGizmo::SnapLocation;
    };
    const FString Align[] = {
        FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", Reference,
            Snap(Location.X), Snap(Location.Y), Snap(Location.Z))};
    FMenuItem AlignItem = FMenus::Lines(Editor, "property.set", "Align to Grid", Align);
    AlignItem.Tooltip = FString::Format("Moves it to the nearest point of the {:.0f} cm grid", FViewportGizmo::SnapLocation);
    Items.Add(MoveTemp(AlignItem));
    Items.Add(FMenus::Command(Editor, "property.reset",
        MCommandArguments().Set("entity", Reference).Set("path", "Transform.Local.Rotation"), "Reset Rotation"));
}

void FViewportMenus::AddFolderItems(TArray<FMenuItem>& Items, const FViewportData& Data, MEditor& Editor, MEntity Selected)
{
    Items.Add(FMenus::SubmenuBegin("Group into Folder", Selected.IsValid() && !Editor.IsPlaying()));
    Items.Add(FMenus::Note("Folder name"));
    Items.Add(FMenus::Field("Enemies", Data.GroupFolder, EViewportAction::TypeGroupFolder));
    Items.Add(FMenus::Action("Group", EViewportAction::GroupIntoFolder, false, !Data.GroupFolder.IsEmpty()));
    Items.Add(FMenus::SubmenuEnd());
    if (Selected.IsValid() && MPrefabLibrary::IsSavedAsObject(Selected))
    {
        Items.Add(FMenus::Command(Editor, "prefab.create",
            MCommandArguments().Set("entity", FWorldCommands::GetReference(Selected)), "Make Prefab from Selection"));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Make Prefab from Selection",
            Selected.IsValid() ? "The selection is part of a prefab instance already: unpack it first"
                               : "Select an entity first"));
    }
}

void FViewportMenus::AddViewItems(TArray<FMenuItem>& Items, const FViewportData& Data, MEditor& Editor, MEntity Selected)
{
    Items.Add(FMenus::BrowseToAsset(Editor, Selected));
    Items.Add(FMenus::Command(Editor, "view.focus"));
    if (Selected.IsValid() && Selected.Has<FCameraComponent>() && Selected.Has<FTransformComponent>())
    {
        Items.Add(FMenus::Command(Editor, "view.pilot",
            MCommandArguments().Set("entity", FWorldCommands::GetReference(Selected)),
            FString::Format("Pilot '{}'", Selected.GetName())));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Pilot Camera", "Select a camera entity first"));
    }
    Items.Add(FMenus::Command(Editor, "view.cameraFromView"));
    Items.Add(FMenus::SubmenuBegin("Bookmark This View", !Editor.GetActiveFile().IsUntitled()));
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        Items.Add(FMenus::Command(Editor, FString::Format("view.bookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
    }
    Items.Add(FMenus::SubmenuEnd());
    const TArray<int32> Slots = FViewBookmarks::GetSlots(Data.Bookmarks, Editor.GetActiveFile().GetReference());
    Items.Add(FMenus::SubmenuBegin("Go to Bookmark", !Slots.IsEmpty()));
    for (const int32 Slot : Slots)
    {
        Items.Add(FMenus::Command(Editor, FString::Format("view.goToBookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
    }
    Items.Add(FMenus::SubmenuEnd());
}

TArray<FMenuItem> FViewportMenus::BuildViewMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const EEditorView Choice : MEditorViewCamera::Views)
    {
        const FString Name = Choice == EEditorView::Perspective
            ? FString("Perspective")
            : FString::Format("{} (orthographic)", MEditorViewCamera::GetName(Choice));
        FMenuItem Item = FMenus::Command(Editor, FViewportCommands::GetViewCommandId(Choice), {}, Name);
        Item.bChecked = Data.GetPane().View.GetPose().View == Choice;
        Items.Add(MoveTemp(Item));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "view.plane", {}, "2D Plane"));
    return Items;
}

FRunResult FViewportMenus::RunMenuItem(FViewportData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
{
    if (Item.Kind != EMenuItemKind::Action && Item.Kind != EMenuItemKind::Field)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EViewportAction>(Item.Action))
    {
    case EViewportAction::ToggleShow:
        for (const FViewportShownThing& Thing : ShownThings)
        {
            if (Item.Value == Thing.Name)
            {
                Data.*Thing.Flag = !(Data.*Thing.Flag);
            }
        }
        SaveShown(Data, Editor);
        break;
    case EViewportAction::ToggleDebug:
        if (MDebugDraw* const Debug = Editor.GetDebugDraw())
        {
            // The debug drawing that is on lasts between runs
            Debug->SetShown(Item.Value, !Debug->IsShown(Item.Value));
            Editor.GetApplication().SetUserSetting("debug.Show", Debug->GetShownList());
        }
        break;
    case EViewportAction::TypeGroupFolder:
        Data.GroupFolder = Choice.Value;
        break;
    case EViewportAction::GroupIntoFolder:
        if (!Data.GroupFolder.IsEmpty())
        {
            (void)Editor.RunCommand("entity.move", MCommandArguments().Set("folder", Data.GroupFolder));
            Data.GroupFolder.Clear();
        }
        break;
    }
    return {};
}

void FViewportMenus::SaveShown(const FViewportData& Data, MEditor& Editor)
{
    TArray<FString> Shown;
    for (const FViewportShownThing& Thing : ShownThings)
    {
        if (Data.*Thing.Flag)
        {
            Shown.Add(FString(Thing.Name));
        }
    }
    Editor.GetApplication().SetUserSetting("editor.ViewportShow", FString::Join(Shown, ","));
}
