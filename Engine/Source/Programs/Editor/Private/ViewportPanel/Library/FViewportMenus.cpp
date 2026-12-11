#include "ViewportPanel/Library/FViewportMenus.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Rendering/Library/FRenderViews.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportCommands.h"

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
    Data.ShowSetting = Editor.GetApplication().Get<MSettings>().Register<FString>(
        {.Name = "editor.ViewportShown",
            .Description = "What the editor's viewport shows: Grid, Sprites, Icons, CameraFrames, Bounds",
            .Section = "Editor",
            .bPreference = true},
        FString("Grid,Sprites,Icons,CameraFrames"));
    Data.ShownRead.Reset();
    ReadShown(Data);
}

void FViewportMenus::ReadShown(FViewportData& Data)
{
    if (!Data.ShowSetting.IsValid() || (Data.ShownRead.IsSet() && Data.ShownRead.GetValue() == Data.ShowSetting.Get()))
    {
        return;
    }
    const FString& Shown = Data.ShowSetting.Get();
    Data.ShownRead = Shown;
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
    Debug->SetShown(Category->Name.GetText(), true);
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
    return Debug != nullptr && (Debug->IsShown(MDebugCategories::Colliders) || Debug->IsShown(MDebugCategories::Bodies));
}

void FViewportMenus::ToggleCollision(MEditor& Editor)
{
    if (MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        // Still colliders, moving bodies and triggers together
        const bool bShow = !IsCollisionShown(Editor);
        for (const FStringView Category : {MDebugCategories::Colliders, MDebugCategories::Bodies, MDebugCategories::Triggers})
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
            ? FMenus::Command(Editor, "view.mode", MCommandArguments().Set("mode", Category.Name.GetText()), Category.Label)
            : FMenus::Action(Category.Label, EViewportAction::ToggleDebug, false, true, Category.Name.GetText());
        Item.bChecked = Debug->IsShown(Category.Name.GetText());
        Item.Tooltip = FString::Format("show {}", Category.Name.GetText());
        Items.Add(MoveTemp(Item));
    }
}

TArray<FMenuItem> FViewportMenus::BuildContextMenu(const FViewportData& Data, MEditor& Editor)
{
    // A hit entity gets the selection's menu under a header that names it; empty ground places and pastes there
    TArray<FMenuItem> Items;
    const MEntity Selected = Data.bContextOnEntity ? Editor.GetSelection() : MEntity();
    const FVector Point = Data.ContextPoint;
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Point.X, Point.Y, Point.Z);
    MCommandArguments Subject;
    Subject.Set("location", At);
    if (Selected.IsValid())
    {
        const int32 SelectedCount = Editor.GetSelectedEntities().Num();
        Items.Add(FMenus::Header(SelectedCount > 1
                ? FString::Format("{} entities", SelectedCount)
                : FString::Format("{} \xC2\xB7 {}", Selected.GetName(), FEntityIcons::GetName(FEntityIcons::GetKind(Selected)))));
        AddSelectionItems(Items, Editor, Selected);
        Subject.Set("entity", FWorldCommands::GetReference(Selected));
    }
    else
    {
        AddPlaceItems(Items, Editor, At);
        Items.Add(FMenus::Paste(Editor));
    }
    FMenus::AddExtensions(Items, Editor, FEditorMenus::ViewportContext.GetText(), Subject);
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

void FViewportMenus::AddSelectionItems(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Selected)
{
    // Editing its prefab, framing and piloting it, the clipboard and delete, then snapping it down and making a prefab
    const FString Reference = FWorldCommands::GetReference(Selected);
    FMenus::AddEditPrefab(Items, Editor, Selected);
    Items.Add(FMenus::BrowseToAsset(Editor, FAssetPlacement::FindAssetOf(Selected)));
    Items.Add(FMenus::Command(Editor, "view.focus"));
    if (Selected.Has<FCameraComponent>() && Selected.Has<FTransformComponent>())
    {
        Items.Add(FMenus::Command(Editor, "view.pilot", MCommandArguments().Set("entity", Reference), "Pilot"));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "entity.duplicate"));
    Items.Add(FMenus::Command(Editor, "edit.copy"));
    Items.Add(FMenus::Paste(Editor));
    Items.Add(FMenus::Command(Editor, "entity.delete", {}, {}, EUITone::Error));
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "view.snapToFloor"));
    FMenus::AddPrefabItems(Items, Editor, Selected);
}

TArray<FMenuItem> FViewportMenus::BuildViewMenu(const FViewportData& Data, MEditor& Editor)
{
    // Perspective and the 2D plane; the navigation disc and the number keys give the views along the axes
    TArray<FMenuItem> Items;
    const FEditorViewPose& Pose = Data.GetPane().View.GetPose();
    FMenuItem Perspective =
        FMenus::Command(Editor, FViewportCommands::GetViewCommandId(EEditorView::Perspective), {}, "Perspective");
    Perspective.bChecked = !Pose.IsOrthographic() && !Data.Piloted.IsValid();
    Items.Add(MoveTemp(Perspective));
    FMenuItem Plane = FMenus::Command(Editor, "view.plane");
    Plane.bChecked = Pose.bPlane;
    Items.Add(MoveTemp(Plane));

    // The camera: one from this view, and the view's bookmarks
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "view.cameraFromView"));
    Items.Add(FMenus::SubmenuBegin("Bookmark This View", !Editor.GetActiveFile().IsUntitled()));
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        Items.Add(FMenus::Command(Editor, FString::Format("view.bookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
    }
    Items.Add(FMenus::SubmenuEnd());
    const TArray<int32> Slots = FViewBookmarks::GetSlots(Data.Bookmarks, Editor.GetActiveFile().GetReference());
    if (!Slots.IsEmpty())
    {
        Items.Add(FMenus::SubmenuBegin("Go to Bookmark"));
        for (const int32 Slot : Slots)
        {
            Items.Add(FMenus::Command(Editor, FString::Format("view.goToBookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
        }
        Items.Add(FMenus::SubmenuEnd());
    }
    return Items;
}

FRunResult FViewportMenus::RunMenuItem(FViewportData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind != EMenuItemKind::Action)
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
    Editor.GetApplication().SetUserSetting("editor.ViewportShown", FString::Join(Shown, ","));
}
