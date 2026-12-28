#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LDebugTogglesLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Common/Libraries/LSelectionCommandsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewBookmarksLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportCommandsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "EditorFramework/EditorSettings/Types/FEditorSettings.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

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

void LViewportMenusLibrary::ReadShown(FViewportData& Data, MEditor& Editor)
{
    const FString& Shown = Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings<FEditorSettings>().ViewportShown;
    if (Data.ShownRead.IsSet() && Data.ShownRead.GetValue() == Shown)
    {
        return;
    }
    Data.ShownRead = Shown;
    for (const FViewportShownThing& Thing : ShownThings)
    {
        Data.*Thing.Flag = Shown.Contains(Thing.Name);
    }
}

FStringView LViewportMenusLibrary::GetMode(MEditor& Editor)
{
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    return Debug != nullptr ? Debug->GetMode() : FStringView();
}

bool LViewportMenusLibrary::SetMode(MEditor& Editor, FStringView Mode)
{
    SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    const FDebugCategory* const Category = Debug != nullptr ? Debug->FindCategory(Mode) : nullptr;
    if (Category == nullptr || !Category->bMode)
    {
        return false;
    }
    Debug->SetShown(Category->Name.GetText(), true);
    return true;
}

FString LViewportMenusLibrary::GetModeLabel(MEditor& Editor)
{
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    const FDebugCategory* const Category = Debug != nullptr ? Debug->FindCategory(Debug->GetMode()) : nullptr;
    return Category != nullptr ? Category->Label : FString();
}

TArray<const FDebugCategory*> LViewportMenusLibrary::GetModes(const SDebugDrawSubsystem& Debug, bool bCommon)
{
    TArray<const FDebugCategory*> Modes;
    for (const FDebugCategory& Category : Debug.GetCategories())
    {
        if (Category.bMode && (Category.BarOrder > 0) == bCommon)
        {
            Modes.Add(&Category);
        }
    }
    if (bCommon)
    {
        Modes.Sort([](const FDebugCategory* Left, const FDebugCategory* Right)
        {
            return Left->BarOrder < Right->BarOrder;
        });
    }
    return Modes;
}

TArray<FMenuItem> LViewportMenusLibrary::BuildModeMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        return Items;
    }
    for (const bool bCommon : {true, false})
    {
        const TArray<const FDebugCategory*> Modes = GetModes(*Debug, bCommon);
        if (!bCommon && !Modes.IsEmpty())
        {
            Items.Add(LMenusLibrary::Separator());
            Items.Add(LMenusLibrary::SubmenuBegin("More"));
        }
        for (const FDebugCategory* const Mode : Modes)
        {
            const FStringView Name = Mode->Name.GetText();
            FMenuItem Item = LMenusLibrary::Command(Editor, "view.mode", FCommandArguments().SetArgument("mode", Name), Mode->Label);
            Item.bChecked = Debug->IsShown(Name);
            Item.Tooltip = FString::Format("In the console: show {}", Name);
            Items.Add(MoveTemp(Item));
        }
        if (!bCommon && !Modes.IsEmpty())
        {
            Items.Add(LMenusLibrary::SubmenuEnd());
        }
    }
    return Items;
}

bool LViewportMenusLibrary::IsCollisionShown(const SDebugDrawSubsystem* Debug)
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

void LViewportMenusLibrary::ToggleCollision(SDebugDrawSubsystem* Debug)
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

TArray<FMenuItem> LViewportMenusLibrary::BuildLayoutMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const FViewportLayoutChoice& Choice : LayoutChoices)
    {
        FMenuItem Item = LMenusLibrary::Command(Editor, "view.layout", FCommandArguments().SetArgument("panes", Choice.Panes), Choice.Label);
        Item.bChecked = Data.Layout == Choice.Layout;
        Items.Add(MoveTemp(Item));
    }
    return Items;
}

TArray<FMenuItem> LViewportMenusLibrary::BuildShowMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    for (const FViewportShownThing& Thing : ShownThings)
    {
        Items.Add(LMenusLibrary::Action(Thing.Label, EViewportAction::ToggleShow, Data.*Thing.Flag, true, Thing.Name));
    }
    AddDebugItems(Items, Editor);
    return Items;
}

void LViewportMenusLibrary::AddDebugItems(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        return;
    }

    for (const FString& Group : LDebugTogglesLibrary::GetGroups(*Debug))
    {
        bool bHeaderAdded = false;
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            if (Category.Group != Group || Category.bMode)
            {
                continue;
            }
            if (!bHeaderAdded)
            {
                Items.Add(LMenusLibrary::Header(Group));
                bHeaderAdded = true;
            }
            const FStringView Name = Category.Name.GetText();
            Items.Add(LMenusLibrary::Action(Category.Label, EViewportAction::ToggleDebug, Debug->IsShown(Name), true, Name, FString::Format("In the console: show {}", Name)));
        }
    }
}

TArray<FMenuItem> LViewportMenusLibrary::BuildContextMenu(const FViewportData& Data, MEditor& Editor)
{
    // A hit entity gets the selection's menu under a header that names it
    TArray<FMenuItem> Items;
    const FEntity Selected = Data.bContextOnEntity ? Editor.GetSelection() : FEntity();
    const FVector Point = Data.ContextPoint;
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Point.X, Point.Y, Point.Z);
    FCommandArguments Subject;
    Subject.SetArgument("location", At);
    if (Selected.IsValid())
    {
        const int32 SelectedCount = Editor.GetSelectedEntities().Num();
        Items.Add(LMenusLibrary::Header(SelectedCount > 1
                ? FString::Format("{} entities", SelectedCount)
                : FString::Format("{} \xC2\xB7 {}", Selected.GetName(), LEntityIconsLibrary::GetName(LEntityIconsLibrary::GetType(Selected)))));
        AddSelectionItems(Items, Editor, Selected);
        Subject.SetArgument("entity", LWorldCommandsLibrary::GetReference(Selected));
    }
    else
    {
        AddPlaceItems(Items, Editor, At);
        Items.Add(LMenusLibrary::Paste(Editor));
    }
    LMenusLibrary::AddExtensions(Items, Editor, FEditorMenus::ViewportContext.GetText(), Subject);
    return Items;
}

void LViewportMenusLibrary::AddPlaceItems(TArray<FMenuItem>& Items, MEditor& Editor, const FString& At)
{
    const auto MakeItem = [&Editor, &At](const FViewportPlaceChoice& Choice)
    {
        TArray<FString> Lines = {FString::Format("entity.create --name={} --location={}", Choice.Name, At),
            FString::Format("component.add --component={}", Choice.Component)};
        if (!Choice.Rotation.IsEmpty())
        {
            Lines.Add(FString::Format("property.set --path=Transform.Local.Rotation --value={}", Choice.Rotation));
        }
        return LMenusLibrary::Lines(Editor, "entity.create", Choice.Label, Lines);
    };

    Items.Add(LMenusLibrary::SubmenuBegin("Place Here", !Editor.IsPlaying()));
    const FString Empty[] = {FString::Format("entity.create --location={}", At)};
    Items.Add(LMenusLibrary::Lines(Editor, "entity.create", "Empty Entity", Empty));
    for (const FViewportPlaceChoice& Choice : PlaceEntities)
    {
        Items.Add(MakeItem(Choice));
    }
    Items.Add(LMenusLibrary::SubmenuBegin("Light"));
    for (const FViewportPlaceChoice& Choice : PlaceLights)
    {
        Items.Add(MakeItem(Choice));
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
    Items.Add(LMenusLibrary::SubmenuBegin("Prefab"));
    LMenusLibrary::AddPrefabs(Items, Editor, FString::Format("--location={}", At));
    Items.Add(LMenusLibrary::SubmenuEnd());
    Items.Add(LMenusLibrary::SubmenuEnd());
}

void LViewportMenusLibrary::AddSelectionItems(TArray<FMenuItem>& Items, MEditor& Editor, FEntity Selected)
{
    // Editing its prefab, framing, piloting, clipboard, delete, snapping, making a prefab
    const FString Reference = LWorldCommandsLibrary::GetReference(Selected);
    LMenusLibrary::AddEditPrefab(Items, Editor, Selected);
    Items.Add(LMenusLibrary::BrowseToAsset(Editor, LAssetPlacementLibrary::FindAssetOf(Editor.GetApplication(), Selected)));
    Items.Add(LMenusLibrary::Command(Editor, "view.focus"));
    if (Selected.HasComponent<CCameraComponent>() && Selected.HasComponent<CTransformComponent>())
    {
        Items.Add(LMenusLibrary::Command(Editor, "view.pilot", FCommandArguments().SetArgument("entity", Reference)));
    }
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "entity.duplicate"));
    Items.Add(LMenusLibrary::Command(Editor, "edit.cut"));
    Items.Add(LMenusLibrary::Command(Editor, "edit.copy"));
    Items.Add(LMenusLibrary::Paste(Editor));
    Items.Add(LMenusLibrary::Command(Editor, "entity.delete", {}, {}, EUITone::Error));
    Items.Add(LMenusLibrary::Separator());
    LSelectionCommandsLibrary::AddEntityItems(Items, Editor);
    Items.Add(LMenusLibrary::Separator());
    Items.Add(LMenusLibrary::Command(Editor, "view.snapToFloor"));
    LMenusLibrary::AddPrefabItems(Items, Editor, Selected);
}

TArray<FMenuItem> LViewportMenusLibrary::BuildViewMenu(const FViewportData& Data, MEditor& Editor)
{
    // Perspective and the 2D plane; the navigation disc and number keys give the axis views
    TArray<FMenuItem> Items;
    const FEditorViewPose& Pose = Data.GetPane().View.GetPose();
    FMenuItem Perspective =
        LMenusLibrary::Command(Editor, LViewportCommandsLibrary::GetViewCommandId(EEditorView::Perspective), {}, "Perspective");
    Perspective.bChecked = !Pose.IsOrthographic() && !Data.Piloted.IsValid();
    Items.Add(MoveTemp(Perspective));
    FMenuItem Plane = LMenusLibrary::Command(Editor, "view.plane");
    Plane.bChecked = Pose.bPlane;
    Items.Add(MoveTemp(Plane));

    // The camera: its speed, one from this view, and the view's bookmarks
    Items.Add(LMenusLibrary::Separator());
    const float Speed = LViewportNavigationLibrary::ReadSavedFlySpeed(Editor);
    Items.Add(LMenusLibrary::SubmenuBegin("Camera Speed"));
    for (const int32 Meters : CameraSpeeds)
    {
        const FString Text = FString::Format("{}", Meters);
        FMenuItem Item = LMenusLibrary::Command(Editor, "view.cameraSpeed", FCommandArguments().SetArgument("speed", Text),
            FString::Format("{} m/s", Text));
        Item.bChecked = Speed == static_cast<float>(Meters) * 100.0f;
        Items.Add(MoveTemp(Item));
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
    Items.Add(LMenusLibrary::Command(Editor, "view.cameraFromView"));
    Items.Add(LMenusLibrary::SubmenuBegin("Bookmark This View", !Editor.GetActiveFile().IsUntitled()));
    for (int32 Slot = 1; Slot <= LViewBookmarksLibrary::SlotCount; ++Slot)
    {
        Items.Add(LMenusLibrary::Command(Editor, FString::Format("view.bookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
    }
    Items.Add(LMenusLibrary::SubmenuEnd());
    const TArray<int32> Slots = LViewBookmarksLibrary::GetSlots(Data.Bookmarks, Editor.GetActiveFile().GetReference());
    if (!Slots.IsEmpty())
    {
        Items.Add(LMenusLibrary::SubmenuBegin("Go to Bookmark"));
        for (const int32 Slot : Slots)
        {
            Items.Add(LMenusLibrary::Command(Editor, FString::Format("view.goToBookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
        }
        Items.Add(LMenusLibrary::SubmenuEnd());
    }
    return Items;
}

TResult<FString> LViewportMenusLibrary::RunMenuItem(FViewportData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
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
        LDebugTogglesLibrary::Toggle(Editor, Item.Value);
        break;
    }
    return FString();
}

void LViewportMenusLibrary::SaveShown(const FViewportData& Data, MEditor& Editor)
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
