#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Modules/Objects/MRegistries.h"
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
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEntityKindRegistry.h"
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
    {"CameraFrames", "Camera Frames", &FViewportData::bShowCameraFrames},
    {"Bounds", "Bounds", &FViewportData::bShowBounds},
    {"Sprites", "Sprites", &FViewportData::bShowSprites},
    {"Icons", "Icons", &FViewportData::bShowIcons},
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
        if (Category.bMode && (Category.MenuOrder > 0) == bCommon)
        {
            Modes.Add(&Category);
        }
    }
    if (bCommon)
    {
        Modes.Sort([](const FDebugCategory* Left, const FDebugCategory* Right)
        {
            return Left->MenuOrder < Right->MenuOrder;
        });
    }
    return Modes;
}

void LViewportMenusLibrary::AddModeItems(TArray<FMenuItem>& Items, MEditor& Editor)
{
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (Debug == nullptr)
    {
        return;
    }
    for (const bool bCommon : {true, false})
    {
        const TArray<const FDebugCategory*> Modes = GetModes(*Debug, bCommon);
        if (!bCommon && !Modes.IsEmpty())
        {
            // Its name shows on the row, so that a rare mode is never on unseen
            const bool bOther = Modes.ContainsByPredicate([Debug](const FDebugCategory* Mode) { return Mode->Name.GetText() == Debug->GetMode(); });
            Items.Add(LMenusLibrary::FoldBegin("Other Modes", bOther ? GetModeLabel(Editor) : FString()));
        }
        for (const FDebugCategory* const Mode : Modes)
        {
            const FStringView Name = Mode->Name.GetText();
            FMenuItem Item = LMenusLibrary::Command(Editor, "view.mode", FCommandArguments().SetArgument("mode", Name), Mode->Label);
            Item.bChecked = Debug->IsShown(Name);
            Item.Pick = EMenuItemPick::Choice;
            Item.Tooltip = FString::Format("In the console: show {}", Name);
            Items.Add(MoveTemp(Item));
        }
        if (!bCommon && !Modes.IsEmpty())
        {
            Items.Add(LMenusLibrary::FoldEnd());
        }
    }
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

TArray<FMenuItem> LViewportMenusLibrary::BuildEditorModeMenu(MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const auto Add = [&Items, &Editor](FName Id, FStringView Command, FStringView Name, FUIIcon Icon)
    {
        FMenuItem Item = LMenusLibrary::Command(Editor, Command, {}, Name);
        Item.bChecked = Editor.GetMode() == Id;
        Item.Icon = Icon;
        Items.Add(MoveTemp(Item));
    };
    Add(FName(), "mode.select", "Select", EUIIcon::MousePointer);
    for (const FEditorModeDesc* const Desc : Editor.GetApplication().GetRegistries().GetRegistry<MEditorModeRegistry>().GetOrdered())
    {
        Add(Desc->Id, FString::Format("mode.{}", FString(Desc->Id.GetText()).ToLower()), Desc->Name, Desc->Icon);
    }
    return Items;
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
    // What people switch every day shows at once, and the rest is in folds
    TArray<FMenuItem> Items;
    AddModeItems(Items, Editor);
    Items.Add(LMenusLibrary::Separator());
    for (const FViewportShownThing& Thing : ShownThings)
    {
        Items.Add(LMenusLibrary::Switch(Thing.Label, EViewportAction::ToggleShow, Data.*Thing.Flag, Thing.Name));
    }
    Items.Add(LMenusLibrary::Separator());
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
        TArray<FMenuItem> Switches;
        int32 On = 0;
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            if (Category.Group == Group && !Category.bMode)
            {
                const FStringView Name = Category.Name.GetText();
                const bool bShown = Debug->IsShown(Name);
                On += bShown ? 1 : 0;
                Switches.Add(LMenusLibrary::Switch(Category.Label, EViewportAction::ToggleDebug, bShown, Name, FString::Format("In the console: show {}", Name)));
            }
        }
        if (!Switches.IsEmpty())
        {
            Items.Add(LMenusLibrary::FoldBegin(Group, On > 0 ? FString::Format("{} on", On) : FString()));
            Items.Append(Switches);
            Items.Add(LMenusLibrary::FoldEnd());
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
                : FString::Format("{} \xC2\xB7 {}", Selected.GetName(), LEntityIconsLibrary::GetName(Editor, Selected))));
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
    const auto MakeItem = [&Editor, &At](const FEntityKindDesc& Kind)
    {
        const FEntityPlacing& Placing = *Kind.Placing;
        TArray<FString> Lines = {FString::Format("entity.create --name={} --location={}", Placing.Name, At),
            FString::Format("component.add --component={}", Kind.Component.GetText())};
        if (const FQuat& Turn = Placing.Rotation; Turn != FQuat::Identity())
        {
            Lines.Add(FString::Format("property.set --path=Transform.Local.Rotation --value=[{}, {}, {}, {}]", Turn.X, Turn.Y, Turn.Z, Turn.W));
        }
        return LMenusLibrary::Lines(Editor, "entity.create", Placing.Label, Lines);
    };

    Items.Add(LMenusLibrary::SubmenuBegin("Place Here", !Editor.IsPlaying()));
    const FString Empty[] = {FString::Format("entity.create --location={}", At)};
    Items.Add(LMenusLibrary::Lines(Editor, "entity.create", "Empty Entity", Empty));

    // The kinds without a group first, then a submenu for each group
    TArray<const FEntityKindDesc*> Kinds = Editor.GetApplication().GetRegistries().GetRegistry<MEntityKindRegistry>().GetSorted();
    Kinds.RemoveAll([](const FEntityKindDesc* Kind)
    {
        return !Kind->Placing.IsSet();
    });
    TArray<FString> Groups = {FString()};
    for (const FEntityKindDesc* const Kind : Kinds)
    {
        Groups.AddUnique(Kind->Placing->Group);
    }
    for (const FString& Group : Groups)
    {
        if (!Group.IsEmpty())
        {
            Items.Add(LMenusLibrary::SubmenuBegin(Group));
        }
        for (const FEntityKindDesc* const Kind : Kinds)
        {
            if (Kind->Placing->Group == Group)
            {
                Items.Add(MakeItem(*Kind));
            }
        }
        if (!Group.IsEmpty())
        {
            Items.Add(LMenusLibrary::SubmenuEnd());
        }
    }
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
    Items.Add(LMenusLibrary::BrowseToAsset(Editor, LAssetPlacementLibrary::FindAssetOf(Editor, Selected)));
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
