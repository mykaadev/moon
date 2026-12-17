#include "ViewportPanel/Library/FViewportMenus.h"

#include "Application/MApplication.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEntityIcons.h"
#include "Common/Library/FSelectionCommands.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "OutlinerPanel/Library/FOutliner.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportCommands.h"
#include "ViewportPanel/Library/FViewportNavigation.h"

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

// The camera speeds of the view menu, in meters per second
static constexpr int32 CameraSpeeds[] = {1, 2, 5, 10, 20, 50, 100};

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
    {"Sky Light", "Sky Light", "SkyLight", {}},
    {"Point Light", "Lamp", "PointLight", {}},
    {"Spot Light", "Spot", "SpotLight", "[0, 0.7071, 0, 0.7071]"},
};

void FViewportMenus::LoadShown(FViewportData& Data, MEditor& Editor)
{
    FSettingDesc Shown;
    Shown.Name = "editor.ViewportShown";
    Shown.Description = "What the editor's viewport shows: Grid, Sprites, Icons, CameraFrames, Bounds";
    Shown.Section = "Editor";
    Shown.bPreference = true;
    Data.ShowSetting = Editor.GetApplication().GetSubsystem<MSettings>().Register<FString>(
        MoveTemp(Shown), FString("Grid,Sprites,Icons,CameraFrames"));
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

TArray<const FDebugCategory*> FViewportMenus::GetBarModes(const MDebugDraw* Debug)
{
    TArray<const FDebugCategory*> Modes;
    if (Debug != nullptr)
    {
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            if (Category.bMode && Category.BarOrder > 0)
            {
                Modes.Add(&Category);
            }
        }
    }
    Modes.Sort([](const FDebugCategory* Left, const FDebugCategory* Right)
    {
        return Left->BarOrder < Right->BarOrder;
    });
    return Modes;
}

bool FViewportMenus::IsCollisionShown(const MDebugDraw* Debug)
{
    if (Debug == nullptr)
    {
        return false;
    }
    for (const FDebugCategory& Category : Debug->GetCategories())
    {
        if (Category.bCollision && Debug->IsShown(Category.Name.GetText()))
        {
            return true;
        }
    }
    return false;
}

void FViewportMenus::ToggleCollision(MDebugDraw* Debug)
{
    if (Debug == nullptr)
    {
        return;
    }
    const bool bShow = !IsCollisionShown(Debug);
    for (const FDebugCategory& Category : Debug->GetCategories())
    {
        if (Category.bCollision)
        {
            Debug->SetShown(Category.Name.GetText(), bShow);
        }
    }
}

TArray<FMenuItem> FViewportMenus::BuildLayoutMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const FViewportLayoutChoice& Choice : LayoutChoices)
    {
        FMenuItem Item = FMenus::Command(Editor, "view.layout", MCommandArguments().SetArgument("panes", Choice.Panes), Choice.Label);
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

    // Modules add to each other's groups, so a group's categories are gathered under one header
    TArray<FString> Groups;
    for (const FDebugCategory& Category : Debug->GetCategories())
    {
        Groups.AddUnique(Category.Group);
    }

    // The view modes, then the debug drawing: a mode is chosen, the rest switch
    for (const FString& Group : Groups)
    {
        Items.Add(FMenus::Header(Group));
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            if (Category.Group != Group)
            {
                continue;
            }
            const FStringView Name = Category.Name.GetText();
            FMenuItem Item = Category.bMode
                ? FMenus::Command(Editor, "view.mode", MCommandArguments().SetArgument("mode", Name), Category.Label)
                : FMenus::Action(Category.Label, EViewportAction::ToggleDebug, false, true, Name);
            Item.bChecked = Debug->IsShown(Name);
            Item.Tooltip = FString::Format("show {}", Name);
            Items.Add(MoveTemp(Item));
        }
    }
}

TArray<FMenuItem> FViewportMenus::BuildContextMenu(const FViewportData& Data, MEditor& Editor)
{
    // A hit entity gets the selection's menu under a header that names it
    TArray<FMenuItem> Items;
    const MEntity Selected = Data.bContextOnEntity ? Editor.GetSelection() : MEntity();
    const FVector Point = Data.ContextPoint;
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Point.X, Point.Y, Point.Z);
    MCommandArguments Subject;
    Subject.SetArgument("location", At);
    if (Selected.IsValid())
    {
        const int32 SelectedCount = Editor.GetSelectedEntities().Num();
        Items.Add(FMenus::Header(SelectedCount > 1
                ? FString::Format("{} entities", SelectedCount)
                : FString::Format("{} \xC2\xB7 {}", Selected.GetName(), FEntityIcons::GetName(FEntityIcons::GetType(Selected)))));
        AddSelectionItems(Items, Editor, Selected);
        Subject.SetArgument("entity", FWorldCommands::GetReference(Selected));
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
        TArray<FString> Lines = {FString::Format("entity.create --name={} --location={}", Choice.Name, At),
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
    // Editing its prefab, framing, piloting, clipboard, delete, snapping, making a prefab
    const FString Reference = FWorldCommands::GetReference(Selected);
    FMenus::AddEditPrefab(Items, Editor, Selected);
    Items.Add(FMenus::BrowseToAsset(Editor, FAssetPlacement::FindAssetOf(Selected)));
    Items.Add(FMenus::Command(Editor, "view.focus"));
    if (Selected.HasComponent<FCameraComponent>() && Selected.HasComponent<FTransformComponent>())
    {
        Items.Add(FMenus::Command(Editor, "view.pilot", MCommandArguments().SetArgument("entity", Reference), "Pilot"));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "entity.duplicate"));
    Items.Add(FMenus::Command(Editor, "edit.cut"));
    Items.Add(FMenus::Command(Editor, "edit.copy"));
    Items.Add(FMenus::Paste(Editor));
    Items.Add(FMenus::Command(Editor, "entity.delete", {}, {}, EUITone::Error));
    Items.Add(FMenus::Separator());
    FSelectionCommands::AddEntityItems(Items, Editor);
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "view.snapToFloor"));
    FMenus::AddPrefabItems(Items, Editor, Selected);
}

TArray<FMenuItem> FViewportMenus::BuildViewMenu(const FViewportData& Data, MEditor& Editor)
{
    // Perspective and the 2D plane; the navigation disc and number keys give the axis views
    TArray<FMenuItem> Items;
    const FEditorViewPose& Pose = Data.GetPane().View.GetPose();
    FMenuItem Perspective =
        FMenus::Command(Editor, FViewportCommands::GetViewCommandId(EEditorView::Perspective), {}, "Perspective");
    Perspective.bChecked = !Pose.IsOrthographic() && !Data.Piloted.IsValid();
    Items.Add(MoveTemp(Perspective));
    FMenuItem Plane = FMenus::Command(Editor, "view.plane");
    Plane.bChecked = Pose.bPlane;
    Items.Add(MoveTemp(Plane));

    // The camera: its speed, one from this view, and the view's bookmarks
    Items.Add(FMenus::Separator());
    const float Speed = FViewportNavigation::ReadSavedFlySpeed(Editor, Data.FlySpeed);
    Items.Add(FMenus::SubmenuBegin("Camera Speed"));
    for (const int32 Meters : CameraSpeeds)
    {
        const FString Text = FString::Format("{}", Meters);
        FMenuItem Item = FMenus::Command(Editor, "view.cameraSpeed", MCommandArguments().SetArgument("speed", Text),
            FString::Format("{} m/s", Text));
        Item.bChecked = Speed == static_cast<float>(Meters) * 100.0f;
        Items.Add(MoveTemp(Item));
    }
    Items.Add(FMenus::SubmenuEnd());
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

TResult<FString> FViewportMenus::RunMenuItem(FViewportData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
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
    return FString();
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
