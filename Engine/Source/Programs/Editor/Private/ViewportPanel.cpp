#include "ViewportPanel.h"

#include "Application/Application.h"
#include "Application/Game.h"
#include "Commands.h"
#include "Editor.h"
#include "Common/UI/EditorMenus.h"
#include "SceneDialogs/Library/SceneDialogs.h"
#include "SceneDocument.h"
#include "Rendering/Renderer.h"
#include "Rendering/Texture.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"
#include "World/Components.h"
#include "World/DebugDraw.h"
#include "World/Prefab.h"
#include "World/Scene.h"
#include "World/TopDownPlane.h"
#include "World/WorldRenderer.h"
#include "WorldCommands.h"

#include <cmath>

// The id of the Viewport panel
static constexpr FStringView ViewportPanelId = "Scene.Viewport";

// The snaps
static constexpr float SnapLocation = 16.0f;
static constexpr float SnapRotationDegrees = 15.0f;
static constexpr float SnapScale = 0.25f;

// The length of a gizmo handle, and how near the mouse must be to take it, in UI pixels
static constexpr float HandleLength = 72.0f;
static constexpr float HandleReach = 7.0f;
static constexpr float RingRadius = 60.0f;

// The axes' colors: X red, Y green, Z blue
static constexpr FColor AxisColors[] = {{238, 107, 107, 255}, {125, 203, 122, 255}, {110, 155, 245, 255}};

// The tools, with their commands and keys
struct FViewportToolInfo
{
    EViewportTool Tool;
    FStringView Id;
    FStringView Title;
    FStringView Key;
    EUIIcon Icon;
};
static constexpr FViewportToolInfo ViewportTools[] = {
    {EViewportTool::Select, "tool.select", "Select", "Q", EUIIcon::Select},
    {EViewportTool::Move, "tool.move", "Move", "W", EUIIcon::Move},
    {EViewportTool::Rotate, "tool.rotate", "Rotate", "E", EUIIcon::Rotate},
    {EViewportTool::Scale, "tool.scale", "Scale", "R", EUIIcon::Scale},
};

// The views, in menu order
static constexpr EEditorView ViewportViews[] = {EEditorView::Perspective, EEditorView::Top, EEditorView::Bottom, EEditorView::Front, EEditorView::Back, EEditorView::Right, EEditorView::Left};

SViewportPanel::SViewportPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

SViewportPanel::~SViewportPanel() = default;

void SViewportPanel::Start()
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetAssets());

    // The shown things last between runs
    ShowSetting = Application.GetSettings().Register<FString>(
        {.Name = "editor.ViewportShow", .Description = "What the editor's viewport shows: Grid, Sprites, Icons, CameraFrames, Bounds"}, FString("Grid,Sprites,Icons,CameraFrames,Bounds"));
    const FString& Shown = ShowSetting.Get();
    bShowGrid = Shown.Contains("Grid");
    bShowSprites = Shown.Contains("Sprites");
    bShowIcons = Shown.Contains("Icons");
    bShowCameraFrames = Shown.Contains("CameraFrames");
    bShowBounds = Shown.Contains("Bounds");

    Application.GetUI().GetPanels().Register({
        .Id = FString(ViewportPanelId),
        .OldIds = {"Level.Viewport"},
        .Title = "Viewport",
        .Group = "Scene",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::Center,
        .bOpenByDefault = true,
        .bCanClose = false,
        .bPassesKeys = true,
        .Draw = [this]()
        {
            Draw();
        },
    });

    // A command for each tool and each view, with the keys of the keybindings board
    MCommands& Commands = Editor.GetCommands();
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        const EViewportTool ToolToSet = Info.Tool;
        Commands.Register({
            .Id = FString(Info.Id),
            .Title = FString::Format("{} Tool", Info.Title),
            .Category = "Viewport",
            .Description = FString::Format("Chooses the {} tool of the viewport.", Info.Title),
            .Shortcut = FString(Info.Key),
            .Run = [this, ToolToSet](const FCommandArguments&) -> TResult<FCommandResult>
            {
                SetTool(ToolToSet);
                return FCommandResult{};
            },
        });
    }
    Commands.Register({
        .Id = "view.mode",
        .Title = "View Mode",
        .Category = "Viewport",
        .Description = "Chooses how the viewport draws the scene: Lit, Unlit, Wireframe, Lighting or Complexity.",
        .Inputs = {{.Name = "mode", .Type = "Lit | Unlit | Wireframe | Lighting | Complexity", .bRequired = true}},
        .Run = [this](const FCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            static constexpr FStringView Names[] = {"Lit", "Unlit", "Wireframe", "Lighting", "Complexity"};
            for (int32 Index = 0; Index < 5; ++Index)
            {
                if (Arguments.Find("mode")->Equals(Names[Index], ECaseSensitivity::Insensitive))
                {
                    Mode = static_cast<EViewMode>(Index);
                    return FCommandResult{};
                }
            }
            return MakeError("There is no view mode '{}': use Lit, Unlit, Wireframe, Lighting or Complexity.", *Arguments.Find("mode"));
        },
    });
    Commands.Register({
        .Id = "view.focus",
        .Title = "Focus on Selection",
        .Category = "Viewport",
        .Description = "Moves the view so the selected entities are in its middle.",
        .Shortcut = "F",
        .CanRun = [this]()
        { return Editor.GetSelection().IsValid() && Editor.GetSelection().Has<FTransformComponent>(); },
        .Run = [this](const FCommandArguments&) -> TResult<FCommandResult>
        {
            // The middle of the selected entities' places
            FVector Sum = FVector::Zero();
            int32 Count = 0;
            for (const FEntity Entity : Editor.GetSelectedEntities())
            {
                if (const FTransformComponent* const Transform = Entity.Find<FTransformComponent>())
                {
                    Sum += Transform->World.Location;
                    ++Count;
                }
            }
            View.Target = Sum / static_cast<float>(FMath::Max(Count, 1));
            return FCommandResult{};
        },
    });
    for (const EEditorView ViewToSet : ViewportViews)
    {
        Commands.Register({
            .Id = FString::Format("view.{}", FString(FEditorViewCamera::GetName(ViewToSet)).ToLower()),
            .Title = FString::Format("{} View", FEditorViewCamera::GetName(ViewToSet)),
            .Category = "Viewport",
            .Description = ViewToSet == EEditorView::Perspective ? FString("Looks at the scene in perspective, orbiting the middle of the view.")
                                                                 : FString::Format("Looks at the scene from the {}, without perspective.", FString(FEditorViewCamera::GetName(ViewToSet)).ToLower()),
            .Shortcut = FString(FEditorViewCamera::GetShortcut(ViewToSet)),
            .Run = [this, ViewToSet](const FCommandArguments&) -> TResult<FCommandResult>
            {
                SetView(ViewToSet);
                return FCommandResult{};
            },
        });
    }
}

void SViewportPanel::Stop()
{
    MApplication& Application = Editor.GetApplication();
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        Editor.GetCommands().Unregister(Info.Id);
    }
    Editor.GetCommands().Unregister("view.mode");
    Editor.GetCommands().Unregister("view.focus");
    for (const EEditorView ViewToRemove : ViewportViews)
    {
        Editor.GetCommands().Unregister(FString::Format("view.{}", FString(FEditorViewCamera::GetName(ViewToRemove)).ToLower()));
    }
    Application.GetSettings().Unregister("editor.ViewportShow");
    Application.GetUI().GetPanels().Unregister(ViewportPanelId);
    Picture.Reset();
    WorldRenderer.Reset();
}

void SViewportPanel::SetView(EEditorView InView)
{
    View.View = InView;
}

FVector SViewportPanel::GetViewCenter() const
{
    return FVector{View.Target.X, View.Target.Y, 0.0f};
}

void SViewportPanel::SaveShowFlags()
{
    struct FShown
    {
        bool bShown;
        FStringView Name;
    };
    const FShown Flags[] = {{bShowGrid, "Grid"}, {bShowSprites, "Sprites"}, {bShowIcons, "Icons"}, {bShowCameraFrames, "CameraFrames"}, {bShowBounds, "Bounds"}};
    TArray<FString> Shown;
    for (const FShown& Flag : Flags)
    {
        if (Flag.bShown)
        {
            Shown.Add(FString(Flag.Name));
        }
    }
    Editor.GetApplication().SetUserSetting("editor.ViewportShow", FString::Join(Shown, ","));
}

void SViewportPanel::Draw()
{
    // A scene that opens shows its 2D plane: top-down from above, a side view from the front
    if (Editor.GetScene().GetOpenCount() != SeenOpenCount)
    {
        SeenOpenCount = Editor.GetScene().GetOpenCount();
        const FEntity SceneSettings = Editor.GetScene().GetSettings();
        const bool bSide = SceneSettings.IsValid() && SceneSettings.Get<FSceneSettingsComponent>().Plane == EScenePlane::Side;
        SetView(bSide ? EEditorView::Front : EEditorView::Top);
    }
    DrawSceneStrip();
    DrawToolBar();

    const float Density = SUI::GetPixelDensity();
    const SUICanvas Canvas("Picture", SUI::GetAvailableSize());
    const FVector2 Size = Canvas.GetSize();
    WantedPictureSize = Size * Density;
    bDrawn = true;
    if (Picture.IsValid())
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }

    // The gizmo takes the mouse first, then the navigation gizmo, then the camera and the selection
    const bool bPlaying = Editor.IsPlaying();
    DrawOverlays(Canvas, Size);
    const bool bOverNavigation = !bPlaying && DrawNavigation(Canvas, Size);
    const bool bGizmo = UpdateGizmo(Canvas);
    const FVector2 Mouse = Canvas.GetMousePosition() * Density;
    if (!bPlaying)
    {
        const FVector2 Delta = Canvas.GetMouseDelta() * Density;
        if (Canvas.IsDragging(EUIMouseButton::Right))
        {
            if (View.IsOrthographic())
            {
                View.Pan(Delta);
            }
            else
            {
                View.Orbit(Delta);
            }
        }
        if (Canvas.IsDragging(EUIMouseButton::Middle))
        {
            View.Pan(Delta);
        }
        if (const float Wheel = Canvas.GetWheel(); Wheel != 0.0f)
        {
            View.Zoom(Wheel, Mouse, WantedPictureSize);
        }
    }
    if (Canvas.WasClicked() && !bGizmo && !bOverNavigation)
    {
        if (bPlaying)
        {
            const FVector2 PlanePoint = PlayCamera.ScreenToWorld(Mouse, WantedPictureSize);
            MWorld& World = Editor.GetShownWorld();
            FEntity Best;
            float BestDistance = 0.0f;
            World.Each<FTransformComponent>(
                [&](FEntity Entity, FTransformComponent& Transform)
                {
                    const float Distance = (PlanePoint - FTopDownPlane::ToPlane(Transform.World.Location)).Length();
                    float Radius = 9.0f * Density / PlayCamera.PixelsPerCentimeter;
                    if (const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>())
                    {
                        Radius = FMath::Max(Radius, FMath::Max(Sprite->Size.X, Sprite->Size.Y) * 0.5f);
                    }
                    if (Distance <= Radius && (!Best.IsValid() || Distance < BestDistance))
                    {
                        Best = Entity;
                        BestDistance = Distance;
                    }
                });
            Editor.Select(Best);
        }
        else
        {
            // A click picks the entity alone; with Ctrl, it joins or leaves the selection
            const FEntity Hit = PickEntity(Editor.GetShownWorld(), Mouse);
            if (SUI::IsCtrlDown())
            {
                Editor.ToggleSelected(Hit);
            }
            else
            {
                Editor.Select(Hit);
            }
        }
    }

    // A right-click without a drag opens the menu of what is under the mouse, or of the spot
    if (!bPlaying && Canvas.WasRightClicked() && !bOverNavigation)
    {
        ContextPoint = View.Unproject(Mouse, WantedPictureSize);
        if (const FEntity Hit = PickEntity(Editor.GetShownWorld(), Mouse); Hit.IsValid() && !Editor.IsSelected(Hit))
        {
            Editor.Select(Hit);
        }
        SUI::OpenPopupMenu("Viewport.Context");
    }
    if (SUI::BeginPopupMenu("Viewport.Context"))
    {
        DrawContextMenu();
        SUI::EndPopupMenu();
    }
}

void SViewportPanel::DrawContextMenu()
{
    // Where, and what is selected
    const FEntity Selected = Editor.GetSelection();
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", ContextPoint.X, ContextPoint.Y, ContextPoint.Z);
    const int32 SelectedCount = Editor.GetSelectedEntities().Num();
    const FString What = SelectedCount > 1 ? FString::Format("{} selected", SelectedCount) : (Selected.IsValid() ? FString(Selected.GetName()) : FString("nothing selected"));
    SEditorMenus::Header(FString::Format("At {:.0f}, {:.0f} \xC2\xB7 {}", ContextPoint.X, ContextPoint.Y, What));

    // Placing at the spot
    if (SUI::BeginMenu("Place Here", !Editor.IsPlaying()))
    {
        const FString Empty[] = {FString::Format("entity.create --location={}", At)};
        SEditorMenus::Commands(Editor, "entity.create", "Empty Entity", Empty);
        const FString Sprite[] = {FString::Format("entity.create --name=Sprite --location={}", At), FString("component.add --component=Sprite")};
        SEditorMenus::Commands(Editor, "entity.create", "Sprite", Sprite);
        const FString Camera[] = {FString::Format("entity.create --name=Camera --location={}", At), FString("component.add --component=Camera")};
        SEditorMenus::Commands(Editor, "entity.create", "Camera", Camera);
        SEditorMenus::Unavailable("Light", "Lights are not built yet: the 2D renderer has no lighting");
        if (SUI::BeginMenu("Prefab"))
        {
            SEditorMenus::PrefabList(Editor, FString::Format("--location={}", At));
            SUI::EndMenu();
        }
        SUI::EndMenu();
    }

    // The selection's transform
    SUI::Separator();
    const FTransformComponent* const Transform = Selected.IsValid() ? Selected.Find<FTransformComponent>() : nullptr;
    if (Transform != nullptr)
    {
        const FString Reference = FWorldCommands::GetReference(Selected);
        const FVector Location = Transform->Local.Location;
        const auto Snap = [](float Value)
        {
            return FMath::Round(Value / SnapLocation) * SnapLocation;
        };
        const FString Align[] = {FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", Reference, Snap(Location.X), Snap(Location.Y), Snap(Location.Z))};
        SEditorMenus::Commands(Editor, "property.set", "Align to Grid", Align);
        SUI::Tooltip(FString::Format("Moves it to the nearest point of the {:.0f} cm grid", SnapLocation));
        SEditorMenus::Command(Editor, "property.reset", FCommandArguments().Set("entity", Reference).Set("path", "Transform.Local.Rotation"), "Reset Rotation");
    }
    else
    {
        SEditorMenus::Unavailable("Align to Grid", "Select an entity with a transform first");
        SEditorMenus::Unavailable("Reset Rotation", "Select an entity with a transform first");
    }
    SEditorMenus::Unavailable("Snap to Floor", "Needs collision, which is not built yet", "End");

    // Folders and prefabs
    SUI::Separator();
    if (SUI::BeginMenu("Group into Folder", Selected.IsValid() && !Editor.IsPlaying()))
    {
        SUI::TextInFont("Folder name", EUIFont::Small, EUITone::Faint);
        SUI::SetNextWidth(SUI::Scaled(140.0f));
        (void)SUI::TextField("GroupFolder", GroupFolder, "Enemies");
        SUI::SameLine();
        if (SUI::Button("Group", EUIButton::Primary) && !GroupFolder.IsEmpty())
        {
            (void)Editor.RunCommand("entity.move", FCommandArguments().Set("folder", GroupFolder));
            GroupFolder.Clear();
            SUI::ClosePopup();
        }
        SUI::EndMenu();
    }
    if (Selected.IsValid() && MPrefabLibrary::IsSavedAsObject(Selected))
    {
        SEditorMenus::Command(Editor, "prefab.create", FCommandArguments().Set("entity", FWorldCommands::GetReference(Selected)), "Make Prefab from Selection");
    }
    else
    {
        SEditorMenus::Unavailable("Make Prefab from Selection", Selected.IsValid() ? "The selection is part of a prefab instance already: unpack it first" : "Select an entity first");
    }

    // The view
    SUI::Separator();
    SEditorMenus::Command(Editor, "view.focus");
    SEditorMenus::Unavailable("Pilot Camera Here", "Looking through a camera entity is not built yet");
    SEditorMenus::Unavailable("Bookmark This View", "View bookmarks are not built yet");
}

void SViewportPanel::DrawSceneStrip()
{
    // One tab: the open scene and how the view sees it; + opens another scene
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Height = SUI::Scaled(26.0f);
    const FString Name = Editor.GetScene().GetName();
    const FString Kind = View.View == EEditorView::Top ? FString("top-down \xC2\xB7 ortho") : (View.IsOrthographic() ? FString::Format("{} \xC2\xB7 ortho", FString(FEditorViewCamera::GetName(View.View)).ToLower()) : FString("3D \xC2\xB7 perspective"));
    const float TabWidth = SUI::MeasureText(Name) + SUI::MeasureText(Kind, EUIFont::Small) + SUI::Scaled(46.0f);
    {
        const SUICanvas Strip("SceneStrip", {SUI::GetAvailableSize().X, Height});
        const FVector2 Size = Strip.GetSize();
        Strip.FillRect({0.0f, 0.0f}, Size, Colors.Base);
        Strip.FillRect({0.0f, 0.0f}, {TabWidth, Size.Y}, Colors.Panel);
        Strip.FillRect({0.0f, 0.0f}, {TabWidth, SUI::Scaled(2.0f)}, Colors.Accent);
        Strip.Line({0.0f, Size.Y - 0.5f}, {Size.X, Size.Y - 0.5f}, Colors.LineSoft);
        const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
        Strip.Text({SUI::Scaled(10.0f), TextTop}, SUI::IconText(EUIIcon::Scene), Colors.TextMuted);
        Strip.Text({SUI::Scaled(28.0f), TextTop}, Name, Colors.Text);
        const SUIFontScope Font(EUIFont::Small);
        Strip.Text({SUI::Scaled(34.0f) + SUI::MeasureText(Name, EUIFont::Text), (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f}, Kind, Colors.TextQuiet);
        Strip.Text({TabWidth + SUI::Scaled(10.0f), TextTop}, "+", Strip.IsHovered() && Strip.GetMousePosition().X > TabWidth ? Colors.Text : Colors.TextMuted);
        if (Strip.WasClicked() && Strip.GetMousePosition().X > TabWidth && Strip.GetMousePosition().X < TabWidth + SUI::Scaled(28.0f) && !Editor.IsPlaying())
        {
            FSceneDialogs::ShowOpen(Editor);
        }
    }
    SUI::Tooltip(Editor.IsPlaying() ? "The scene being played" : "The open scene; + opens another one");
}

void SViewportPanel::DrawToolBar()
{
    // The tools, each lit while chosen
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        if (SUI::ToolButton("", Info.Icon, Tool == Info.Tool ? EUITone::Accent : EUITone::Muted))
        {
            Tool = Info.Tool;
        }
        SUI::Tooltip(FString::Format("{} ({})", Info.Title, Info.Key));
        SUI::SameLine(2.0f);
    }

    // The snaps
    SUI::SameLine(10.0f);
    if (SUI::ToolButton("16", EUIIcon::Grid, bSnapLocation ? EUITone::Accent : EUITone::Dim))
    {
        bSnapLocation = !bSnapLocation;
    }
    SUI::Tooltip("Snap location to a 16 cm grid");
    SUI::SameLine(2.0f);
    if (SUI::ToolButton("15\xC2\xB0", EUIIcon::Rotate, bSnapRotation ? EUITone::Accent : EUITone::Dim))
    {
        bSnapRotation = !bSnapRotation;
    }
    SUI::Tooltip("Snap rotation to 15\xC2\xB0");
    SUI::SameLine(2.0f);
    if (SUI::ToolButton("0.25", EUIIcon::Scale, bSnapScale ? EUITone::Accent : EUITone::Dim))
    {
        bSnapScale = !bSnapScale;
    }
    SUI::Tooltip("Snap scale to 0.25");

    // At the end: the view modes and the Show menu
    static constexpr FStringView ModeNames[] = {"Lit", "Unlit", "Wireframe", "Lighting", "Complexity"};
    static constexpr FStringView ModeTips[] = {"Final lighting", "Base colour only", "Edges only", "Lighting only, no colour", "Cost per pixel"};
    const float ModesWidth = SUI::GetSegmentedWidth(ModeNames);
    const FString ShowLabel = FString::Format("Show  {}", SUI::IconText(EUIIcon::ChevronDown));
    SUI::SameLine();
    SUI::AlignRight(ModesWidth + SUI::GetButtonWidth(ShowLabel) + SUI::GetItemSpacing().X);
    int32 Selected = static_cast<int32>(Mode);
    if (SUI::Segmented("Viewport.Mode", ModeNames, Selected, ModeTips))
    {
        Mode = static_cast<EViewMode>(Selected);
    }
    SUI::SameLine();
    if (SUI::Button(ShowLabel, EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Viewport.Show");
    }
    if (SUI::BeginPopupMenu("Viewport.Show"))
    {
        struct FShowItem
        {
            bool* bShown;
            FStringView Name;
        };
        const FShowItem Items[] = {{&bShowGrid, "Grid"}, {&bShowSprites, "Sprites"}, {&bShowIcons, "Icons"}, {&bShowCameraFrames, "Camera frames"}, {&bShowBounds, "Bounds"}};
        bool bChanged = false;
        for (const FShowItem& Item : Items)
        {
            if (SUI::MenuItem(Item.Name, "", *Item.bShown))
            {
                *Item.bShown = !*Item.bShown;
                bChanged = true;
            }
        }

        // The debug drawing, by group; the same switches as the console's show, kept in debug.Show
        if (MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>())
        {
            FString Group;
            for (const FDebugCategory& Category : Debug->GetCategories())
            {
                if (Category.Group != Group)
                {
                    Group = Category.Group;
                    SEditorMenus::Header(Group);
                }
                if (SUI::MenuItem(Category.Label, "", Debug->IsShown(Category.Name)))
                {
                    Debug->SetShown(Category.Name, !Debug->IsShown(Category.Name));
                    Editor.GetApplication().SetUserSetting("debug.Show", Debug->GetShownList());
                }
                SUI::Tooltip(FString::Format("show {}", Category.Name));
            }
        }
        SUI::EndPopupMenu();
        if (bChanged)
        {
            SaveShowFlags();
        }
    }
}

void SViewportPanel::DrawDebugShape(const SUICanvas& Canvas, const FDebugShape& Shape) const
{
    // Each shape as projected lines, so it lies on the scene's plane in any view
    TArray<FVector> Points;
    const FVector2 Center = FTopDownPlane::ToPlane(Shape.From);
    switch (Shape.Kind)
    {
        case EDebugShape::Line:
            Points = {Shape.From, Shape.To};
            break;
        case EDebugShape::Circle:
            for (int32 Index = 0; Index <= 32; ++Index)
            {
                Points.Add(FTopDownPlane::FromPlane(Center + FVector2::FromAngle(2.0f * FMath::Pi * static_cast<float>(Index) / 32.0f) * Shape.Radius, Shape.From.Z));
            }
            break;
        case EDebugShape::Box:
        {
            const FVector2 Along = FVector2::FromAngle(FTopDownPlane::ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
            const FVector2 Across = FVector2{-Along.Y, Along.X}.GetSafeNormal() * (Shape.Size.Y * 0.5f);
            for (const FVector2 Corner : {Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across, Center + Along + Across})
            {
                Points.Add(FTopDownPlane::FromPlane(Corner, Shape.From.Z));
            }
            break;
        }
    }
    for (int32 Index = 1; Index < Points.Num(); ++Index)
    {
        const FViewPoint From = ToCanvas(Points[Index - 1]);
        const FViewPoint To = ToCanvas(Points[Index]);
        if (From.Depth > 0.0f && To.Depth > 0.0f)
        {
            Canvas.Line(From.Screen, To.Screen, Shape.Color, 1.0f);
        }
    }
}

FViewPoint SViewportPanel::ToCanvas(const FVector& Location) const
{
    FViewPoint Point = View.Project(Location, WantedPictureSize);
    Point.Screen = Point.Screen / SUI::GetPixelDensity();
    return Point;
}

FVector SViewportPanel::GetRotationAxis() const
{
    switch (View.View)
    {
    case EEditorView::Front:
    case EEditorView::Back:
        return {1.0f, 0.0f, 0.0f};
    case EEditorView::Right:
    case EEditorView::Left:
        return {0.0f, 1.0f, 0.0f};
    default:
        return {0.0f, 0.0f, 1.0f};
    }
}

FVector2 SViewportPanel::GetHandleEnd(const FVector& Origin, const FVector& Axis, float& Length) const
{
    // A handle is HandleLength pixels long on the canvas, whatever the zoom
    const FViewPoint Start = ToCanvas(Origin);
    const FViewPoint Probe = ToCanvas(Origin + Axis * 10.0f);
    const float PixelsPerTen = (Probe.Screen - Start.Screen).Length();
    if (PixelsPerTen < 1.0e-3f)
    {
        Length = 0.0f;
        return Start.Screen;
    }
    Length = HandleLength * 10.0f / PixelsPerTen;
    return Start.Screen + (Probe.Screen - Start.Screen) * (HandleLength / PixelsPerTen);
}

bool SViewportPanel::UpdateGizmo(const SUICanvas& Canvas)
{
    // The gizmo works on the selection in the edit world, or the play world while paused
    const FEntity Entity = Editor.GetSelection();
    FTransformComponent* const Transform = Entity.IsValid() ? Entity.Find<FTransformComponent>() : nullptr;
    const bool bUsable = Transform != nullptr && Tool != EViewportTool::Select && (!Editor.IsPlaying() || Editor.IsPaused());
    if (!bUsable)
    {
        Dragging = EGizmoPart::None;
        return false;
    }
    const FVector Origin = Transform->World.Location;
    const FVector2 Center = ToCanvas(Origin).Screen;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FVector Axes[] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};

    // A press on a handle starts a drag
    if (Dragging == EGizmoPart::None && Canvas.WasClicked())
    {
        EGizmoPart Part = EGizmoPart::None;
        if (Tool == EViewportTool::Rotate)
        {
            Part = FMath::Abs((Mouse - Center).Length() - RingRadius) <= HandleReach ? EGizmoPart::Ring : EGizmoPart::None;
        }
        else
        {
            if (Tool == EViewportTool::Scale && (Mouse - Center).Length() <= HandleReach + 2.0f)
            {
                Part = EGizmoPart::Center;
            }
            for (int32 Index = 0; Index < 3 && Part == EGizmoPart::None; ++Index)
            {
                float Length = 0.0f;
                const FVector Axis = Tool == EViewportTool::Scale ? Transform->World.Rotation.RotateVector(Axes[Index]) : Axes[Index];
                const FVector2 End = GetHandleEnd(Origin, Axis, Length);
                const FVector2 Along = End - Center;
                const float AlongLength = Along.Length();
                if (AlongLength < 8.0f)
                {
                    continue;
                }
                const float T = FMath::Clamp(FVector2::DotProduct(Mouse - Center, Along) / (AlongLength * AlongLength), 0.0f, 1.15f);
                if ((Center + Along * T - Mouse).Length() <= HandleReach && T > 0.15f)
                {
                    Part = static_cast<EGizmoPart>(static_cast<int32>(EGizmoPart::AxisX) + Index);
                }
            }
        }
        if (Part != EGizmoPart::None)
        {
            Dragging = Part;
            DragEntity = Entity;
            DragStart = Mouse;
            DragStartWorld = Transform->World;
            DragStartLocal = Transform->Local;
            bDragTransaction = false;

            // A move carries the other selected entities along; one whose parent is selected too moves with its parent
            DragOthers.SetNum(0);
            DragOthersStart.SetNum(0);
            for (const FEntity Other : Editor.GetSelectedEntities())
            {
                bool bParentSelected = false;
                for (FEntity Parent = Other.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
                {
                    bParentSelected = bParentSelected || Editor.IsSelected(Parent);
                }
                if (Tool == EViewportTool::Move && Other != Entity && !bParentSelected && Other.Has<FTransformComponent>())
                {
                    DragOthers.Add(Other);
                    DragOthersStart.Add(Other.Get<FTransformComponent>().World);
                }
            }
        }
    }
    if (Dragging == EGizmoPart::None)
    {
        return false;
    }

    // The drag ends when the button comes up
    if (!Canvas.IsDragging(EUIMouseButton::Left) || DragEntity != Entity)
    {
        if (bDragTransaction)
        {
            MTransactions& Transactions = Editor.GetTransactions();
            if (Transactions.IsOpen() && Entity.IsValid())
            {
                const FTransform& Local = Entity.Get<FTransformComponent>().Local;
                const FString Reference = FWorldCommands::GetReference(Entity);
                Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", Reference, Local.Location.X, Local.Location.Y, Local.Location.Z));
                Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Rotation --value=[{}, {}, {}, {}]", Reference, Local.Rotation.X, Local.Rotation.Y, Local.Rotation.Z, Local.Rotation.W));
                Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Scale --value=[{}, {}, {}]", Reference, Local.Scale.X, Local.Scale.Y, Local.Scale.Z));
                for (const FEntity Other : DragOthers)
                {
                    if (Other.IsValid())
                    {
                        const FVector& Location = Other.Get<FTransformComponent>().Local.Location;
                        Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", FWorldCommands::GetReference(Other), Location.X, Location.Y, Location.Z));
                    }
                }
                Transactions.End();
            }
        }
        Dragging = EGizmoPart::None;
        bDragTransaction = false;
        return true;
    }

    // The first move opens the transaction, while the transform is still as it was
    const FVector2 Moved = Mouse - DragStart;
    if (!bDragTransaction && Moved.Length() < 1.0f)
    {
        return true;
    }
    if (!bDragTransaction && !Editor.IsPlaying())
    {
        static constexpr FStringView Titles[] = {"Select", "Move", "Rotate", "Scale"};
        const FString What = DragOthers.IsEmpty() ? FString(Entity.GetName()) : FString::Format("{} entities", DragOthers.Num() + 1);
        Editor.GetTransactions().Begin(FString::Format("{} {}", Titles[static_cast<int32>(Tool)], What), EChangeSource::Editor);
        Editor.GetTransactions().Modify(Entity);
        for (const FEntity Other : DragOthers)
        {
            Editor.GetTransactions().Modify(Other);
        }
        bDragTransaction = true;
    }

    // The new world transform, from the drag, snapped
    FTransform World = DragStartWorld;
    if (Tool == EViewportTool::Move && Dragging >= EGizmoPart::AxisX && Dragging <= EGizmoPart::AxisZ)
    {
        const int32 Index = static_cast<int32>(Dragging) - static_cast<int32>(EGizmoPart::AxisX);
        float Length = 0.0f;
        const FVector2 Along = GetHandleEnd(DragStartWorld.Location, Axes[Index], Length) - ToCanvas(DragStartWorld.Location).Screen;
        const float Pixels = Along.Length();
        if (Pixels > 1.0e-3f)
        {
            float Delta = FVector2::DotProduct(Moved, Along / Pixels) * Length / Pixels;
            float Value = (&DragStartWorld.Location.X)[Index] + Delta;
            if (bSnapLocation)
            {
                Value = FMath::Round(Value / SnapLocation) * SnapLocation;
            }
            (&World.Location.X)[Index] = Value;
        }
    }
    else if (Tool == EViewportTool::Rotate)
    {
        // The angle swept around the center, counterclockwise on the screen. A positive turn about +Z takes +X toward +Y,
        // which is clockwise from above, so an axis that points at the viewer turns the other way
        const FVector2 From = DragStart - Center;
        const FVector2 To = Mouse - Center;
        float Degrees = FMath::RadiansToDegrees(FMath::Atan2(-To.Y, To.X) - FMath::Atan2(-From.Y, From.X));
        Degrees = Degrees > 180.0f ? Degrees - 360.0f : (Degrees < -180.0f ? Degrees + 360.0f : Degrees);
        if (bSnapRotation)
        {
            Degrees = FMath::Round(Degrees / SnapRotationDegrees) * SnapRotationDegrees;
        }
        const FVector Axis = GetRotationAxis();
        const float Sign = FVector::DotProduct(Axis, View.GetForward()) < 0.0f ? -1.0f : 1.0f;
        World.Rotation = FQuat::FromAxisAngle(Axis, FMath::DegreesToRadians(Degrees) * Sign) * DragStartWorld.Rotation;
    }
    else if (Tool == EViewportTool::Scale)
    {
        FVector Scale = DragStartLocal.Scale;
        if (Dragging == EGizmoPart::Center)
        {
            const float Factor = FMath::Max(1.0f - Moved.Y / 100.0f, 0.01f);
            Scale = DragStartLocal.Scale * Factor;
        }
        else
        {
            const int32 Index = static_cast<int32>(Dragging) - static_cast<int32>(EGizmoPart::AxisX);
            float Length = 0.0f;
            const FVector2 Along = GetHandleEnd(DragStartWorld.Location, DragStartWorld.Rotation.RotateVector(Axes[Index]), Length) - ToCanvas(DragStartWorld.Location).Screen;
            const float Pixels = Along.Length();
            if (Pixels > 1.0e-3f)
            {
                (&Scale.X)[Index] = (&DragStartLocal.Scale.X)[Index] * FMath::Max(1.0f + FVector2::DotProduct(Moved, Along / Pixels) / Pixels, 0.01f);
            }
        }
        if (bSnapScale)
        {
            for (int32 Index = 0; Index < 3; ++Index)
            {
                (&Scale.X)[Index] = FMath::Max(FMath::Round((&Scale.X)[Index] / SnapScale) * SnapScale, SnapScale);
            }
        }
        Transform->Local.Scale = Scale;
        Transform->bTeleport = true;
        Editor.GetShownWorld().RefreshTransforms();
        return true;
    }

    // The local transform that gives that world transform under the parent
    const FEntity Parent = Entity.GetParent();
    const FTransformComponent* const ParentTransform = Parent.IsValid() ? Parent.Find<FTransformComponent>() : nullptr;
    const FTransform Local = ParentTransform != nullptr ? World.GetRelativeTo(ParentTransform->World) : World;
    Transform->Local.Location = Local.Location;
    Transform->Local.Rotation = Local.Rotation;
    Transform->bTeleport = true;

    // The others move by the same distance in the world, each under its own parent
    const FVector Moved3 = World.Location - DragStartWorld.Location;
    for (int32 Index = 0; Index < DragOthers.Num(); ++Index)
    {
        const FEntity Other = DragOthers[Index];
        if (!Other.IsValid())
        {
            continue;
        }
        FTransform OtherWorld = DragOthersStart[Index];
        OtherWorld.Location += Moved3;
        const FEntity OtherParent = Other.GetParent();
        const FTransformComponent* const OtherParentTransform = OtherParent.IsValid() ? OtherParent.Find<FTransformComponent>() : nullptr;
        FTransformComponent& OtherTransform = Other.Get<FTransformComponent>();
        OtherTransform.Local.Location = (OtherParentTransform != nullptr ? OtherWorld.GetRelativeTo(OtherParentTransform->World) : OtherWorld).Location;
        OtherTransform.bTeleport = true;
    }
    Editor.GetShownWorld().RefreshTransforms();
    return true;
}

void SViewportPanel::DrawOverlays(const SUICanvas& Canvas, FVector2 Size)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    MWorld& World = Editor.GetShownWorld();
    const FEntity Selection = Editor.GetSelection();
    const bool bPlaying = Editor.IsPlaying();

    // Playing: an amber frame, a banner and the stats
    if (bPlaying)
    {
        Canvas.StrokeRect({1.0f, 1.0f}, Size - FVector2{1.0f, 1.0f}, Colors.Warning, SUI::Scaled(2.0f));
        const SUIFontScope Font(EUIFont::Small);
        const FStringView Banner = Editor.IsPaused() ? FStringView("Paused \xC2\xB7 step one frame at a time") : FStringView("Playing in editor \xC2\xB7 changes are discarded on Stop");
        const float Width = SUI::MeasureText(Banner, EUIFont::Small) + SUI::Scaled(30.0f);
        const float Height = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(6.0f);
        const FVector2 Min{(Size.X - Width) * 0.5f, SUI::Scaled(8.0f)};
        Canvas.FillRect(Min, Min + FVector2{Width, Height}, FColor{40, 30, 12, 235}, Height * 0.5f);
        Canvas.StrokeRect(Min, Min + FVector2{Width, Height}, FColor::FromHex(0x6B5326), 1.0f, Height * 0.5f);
        Canvas.FillCircle(Min + FVector2{SUI::Scaled(12.0f), Height * 0.5f}, SUI::Scaled(3.0f), Colors.Warning);
        Canvas.Text(Min + FVector2{SUI::Scaled(20.0f), SUI::Scaled(3.0f)}, Banner, FColor::FromHex(0xF2CC8F));

        MApplication& Application = Editor.GetApplication();
        const float FrameRate = Application.GetFrameRate();
        const FString Stats = FString::Format("fps       {}\nfixed     {:.0f} Hz\nframe     {}\nentities  {}\ndraws     {} \xC2\xB7 {} tris", Editor.IsPaused() || FrameRate <= 0.0f ? FString("\xE2\x80\x94") : FString::Format("{:.0f}", FrameRate),
            1.0f / Application.GetFixedDeltaTime(), Application.GetFrameCount(), World.GetEntityCount(), DrawnSprites, DrawnSprites * 2);
        const SUIFontScope Mono(EUIFont::MonoSmall);
        const float StatsWidth = SUI::MeasureText("draws     000 \xC2\xB7 000 tris", EUIFont::MonoSmall) + SUI::Scaled(16.0f);
        const float StatsHeight = SUI::GetLineHeight(EUIFont::MonoSmall) * 5.0f + SUI::Scaled(12.0f);
        const FVector2 StatsMin{Size.X - StatsWidth - SUI::Scaled(8.0f), SUI::Scaled(8.0f)};
        Canvas.FillRect(StatsMin, StatsMin + FVector2{StatsWidth, StatsHeight}, FColor{12, 14, 17, 230}, SUI::Scaled(3.0f));
        Canvas.StrokeRect(StatsMin, StatsMin + FVector2{StatsWidth, StatsHeight}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
        float Line = StatsMin.Y + SUI::Scaled(6.0f);
        for (const FString& Text : Stats.Split("\n"))
        {
            Canvas.Text({StatsMin.X + SUI::Scaled(8.0f), Line}, Text, Colors.TextMuted);
            Line += SUI::GetLineHeight(EUIFont::MonoSmall);
        }
        return;
    }

    // The colliders whose debug drawing is on, as the game would show them
    if (const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>())
    {
        TArray<FDebugShape> Shapes;
        Debug->AddColliderShapes(World, 1.0f, Shapes);
        for (const FDebugShape& Shape : Shapes)
        {
            DrawDebugShape(Canvas, Shape);
        }
    }

    // Camera frames, with the camera's name and the size it shows
    World.Each<FCameraComponent, FTransformComponent>(
        [&](FEntity Entity, FCameraComponent& Camera, FTransformComponent& Transform)
        {
            if (!bShowCameraFrames)
            {
                return;
            }
            const float HalfHeight = Camera.ViewSize * 0.5f;
            const float HalfWidth = HalfHeight * 16.0f / 9.0f;
            const FVector2 Center = FTopDownPlane::ToPlane(Transform.World.Location);
            FVector2 Corners[4];
            const FVector2 Offsets[] = {{-HalfWidth, HalfHeight}, {HalfWidth, HalfHeight}, {HalfWidth, -HalfHeight}, {-HalfWidth, -HalfHeight}};
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Corners[Index] = ToCanvas(FTopDownPlane::FromPlane(Center + Offsets[Index], 0.0f)).Screen;
            }
            const FColor Color = Editor.IsSelected(Entity) ? Colors.Accent : Colors.TextFaint.WithAlpha(150);
            for (int32 Index = 0; Index < 4; ++Index)
            {
                Canvas.DashedLine(Corners[Index], Corners[(Index + 1) % 4], Color, SUI::Scaled(6.0f), SUI::Scaled(4.0f));
            }
            const SUIFontScope Font(EUIFont::MonoSmall);
            Canvas.Text(Corners[0] + FVector2{SUI::Scaled(4.0f), SUI::Scaled(3.0f)}, FString::Format("{} \xC2\xB7 {:.0f} \xC3\x97 {:.0f}", Entity.GetName(), HalfWidth * 2.0f, HalfHeight * 2.0f), Color);
        });

    // A marker on every entity (a camera shows as a camera), the selected one larger, with its bounds
    if (bShowIcons || bShowBounds)
    {
        World.Each<FTransformComponent>(
            [&](FEntity Entity, FTransformComponent& Transform)
            {
                const bool bSelected = Editor.IsSelected(Entity);
                const FViewPoint Point = ToCanvas(Transform.World.Location);
                if (Point.Depth <= 0.0f || Editor.IsHiddenInEditor(Entity))
                {
                    return;
                }
                if (bShowIcons)
                {
                    const FColor Color = bSelected ? Colors.Accent : Colors.TextFaint;
                    if (Entity.Has<FCameraComponent>())
                    {
                        const FVector2 Half{SUI::Scaled(8.0f), SUI::Scaled(5.5f)};
                        Canvas.FillRect(Point.Screen - Half - FVector2{SUI::Scaled(2.0f), 0.0f}, Point.Screen + Half - FVector2{SUI::Scaled(5.0f), 0.0f}, FColor{17, 19, 23, 220}, SUI::Scaled(2.0f));
                        Canvas.StrokeRect(Point.Screen - Half - FVector2{SUI::Scaled(2.0f), 0.0f}, Point.Screen + Half - FVector2{SUI::Scaled(5.0f), 0.0f}, Color, 1.5f, SUI::Scaled(2.0f));
                        Canvas.Line(Point.Screen + FVector2{SUI::Scaled(4.0f), 0.0f}, Point.Screen + FVector2{SUI::Scaled(9.0f), -SUI::Scaled(4.0f)}, Color, 1.5f);
                        Canvas.Line(Point.Screen + FVector2{SUI::Scaled(4.0f), 0.0f}, Point.Screen + FVector2{SUI::Scaled(9.0f), SUI::Scaled(4.0f)}, Color, 1.5f);
                    }
                    else
                    {
                        Canvas.StrokeCircle(Point.Screen, SUI::Scaled(bSelected ? 7.0f : 4.0f), Color, bSelected ? 2.0f : 1.0f);
                    }
                }
                if (bShowBounds && bSelected)
                {
                    if (const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>())
                    {
                        const FVector2 Center = FTopDownPlane::ToPlane(Transform.World.Location);
                        const float Angle = FTopDownPlane::ToPlaneAngle(Transform.World.Rotation);
                        const FVector2 U = FVector2::FromAngle(Angle) * (Sprite->Size.X * Transform.World.Scale.X * 0.5f);
                        const FVector2 V = FVector2::FromAngle(Angle - FMath::Pi * 0.5f) * (Sprite->Size.Y * Transform.World.Scale.Y * 0.5f);
                        const FVector2 Corners[] = {Center - U - V, Center + U - V, Center + U + V, Center - U + V};
                        for (int32 Index = 0; Index < 4; ++Index)
                        {
                            const FVector2 From = ToCanvas(FTopDownPlane::FromPlane(Corners[Index], Transform.World.Location.Z)).Screen;
                            const FVector2 To = ToCanvas(FTopDownPlane::FromPlane(Corners[(Index + 1) % 4], Transform.World.Location.Z)).Screen;
                            Canvas.Line(From, To, Colors.Accent, 1.5f);
                        }
                    }
                }
            });
    }

    // The gizmo of the tool on the selection: arrows, a ring, or boxes
    const FTransformComponent* const Transform = Selection.IsValid() ? Selection.Find<FTransformComponent>() : nullptr;
    if (Transform != nullptr && Tool != EViewportTool::Select)
    {
        const FVector Origin = Transform->World.Location;
        const FVector2 Center = ToCanvas(Origin).Screen;
        const FVector Axes[] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
        if (Tool == EViewportTool::Rotate)
        {
            const FVector Axis = GetRotationAxis();
            const int32 AxisIndex = Axis.X > 0.5f ? 0 : (Axis.Y > 0.5f ? 1 : 2);
            Canvas.StrokeCircle(Center, RingRadius, AxisColors[AxisIndex].WithAlpha(Dragging == EGizmoPart::Ring ? 255 : 220), Dragging == EGizmoPart::Ring ? 3.5f : 2.5f);
        }
        else
        {
            for (int32 Index = 0; Index < 3; ++Index)
            {
                float Length = 0.0f;
                const FVector Axis = Tool == EViewportTool::Scale ? Transform->World.Rotation.RotateVector(Axes[Index]) : Axes[Index];
                const FVector2 End = GetHandleEnd(Origin, Axis, Length);
                const FVector2 Along = End - Center;
                if (Along.Length() < 8.0f)
                {
                    continue;
                }
                const bool bActive = Dragging == static_cast<EGizmoPart>(static_cast<int32>(EGizmoPart::AxisX) + Index);
                const FColor Color = bActive ? FColor::FromHex(0xF2CC8F) : AxisColors[Index];
                Canvas.Line(Center, End, Color, 2.5f);
                const FVector2 Direction = Along / Along.Length();
                const FVector2 Side{-Direction.Y, Direction.X};
                if (Tool == EViewportTool::Move)
                {
                    const FVector2 Tip = End + Direction * SUI::Scaled(12.0f);
                    for (float Step = 0.0f; Step <= 1.0f; Step += 0.1f)
                    {
                        Canvas.Line(End + Side * (SUI::Scaled(5.0f) * (1.0f - Step)) + Direction * (SUI::Scaled(12.0f) * Step), End - Side * (SUI::Scaled(5.0f) * (1.0f - Step)) + Direction * (SUI::Scaled(12.0f) * Step), Color, 1.5f);
                    }
                    Canvas.Line(End, Tip, Color, 1.0f);
                }
                else
                {
                    const FVector2 Half{SUI::Scaled(5.0f), SUI::Scaled(5.0f)};
                    Canvas.FillRect(End - Half, End + Half, Color);
                }
            }
            if (Tool == EViewportTool::Scale)
            {
                const FVector2 Half{SUI::Scaled(6.0f), SUI::Scaled(6.0f)};
                Canvas.FillRect(Center - Half, Center + Half, Dragging == EGizmoPart::Center ? FColor::FromHex(0xF2CC8F) : Colors.Text);
            }
        }
    }

    // The complexity legend
    if (Mode == EViewMode::Complexity)
    {
        const SUIFontScope Font(EUIFont::Small);
        const float Width = SUI::Scaled(220.0f);
        const float Height = SUI::GetLineHeight(EUIFont::Small) * 2.0f + SUI::Scaled(26.0f);
        const FVector2 Min{Size.X - Width - SUI::Scaled(8.0f), Size.Y - Height - SUI::Scaled(8.0f)};
        Canvas.FillRect(Min, Min + FVector2{Width, Height}, FColor{12, 14, 17, 230}, SUI::Scaled(3.0f));
        Canvas.StrokeRect(Min, Min + FVector2{Width, Height}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
        Canvas.Text(Min + FVector2{SUI::Scaled(9.0f), SUI::Scaled(6.0f)}, "Complexity \xC2\xB7 sprites drawn on each pixel", Colors.Text);
        const float BarTop = Min.Y + SUI::Scaled(10.0f) + SUI::GetLineHeight(EUIFont::Small);
        const float BarWidth = Width - SUI::Scaled(18.0f);
        for (int32 Step = 0; Step < 32; ++Step)
        {
            const float T = static_cast<float>(Step) / 31.0f;
            const FColor Heat = FColor::FromHsv(120.0f * (1.0f - T), 0.65f, 0.6f);
            const float Left = Min.X + SUI::Scaled(9.0f) + BarWidth * static_cast<float>(Step) / 32.0f;
            Canvas.FillRect({Left, BarTop}, {Left + BarWidth / 32.0f + 1.0f, BarTop + SUI::Scaled(8.0f)}, Heat);
        }
        Canvas.Text({Min.X + SUI::Scaled(9.0f), BarTop + SUI::Scaled(10.0f)}, "one", Colors.TextFaint);
        Canvas.Text({Min.X + Width - SUI::Scaled(9.0f) - SUI::MeasureText("four or more", EUIFont::Small), BarTop + SUI::Scaled(10.0f)}, "four or more", Colors.TextFaint);
    }
}

bool SViewportPanel::DrawNavigation(const SUICanvas& Canvas, FVector2 Size)
{
    // A disc with the three axes as the view sees them; a click on a ball looks along that axis
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Radius = SUI::Scaled(45.0f);
    const FVector2 Center{SUI::Scaled(6.0f) + Radius, Size.Y - SUI::Scaled(6.0f) - Radius};
    const FVector2 Mouse = Canvas.GetMousePosition();
    Canvas.FillCircle(Center, Radius, FColor{12, 14, 17, 140});
    struct FBall
    {
        FVector Axis;
        int32 Color;
        bool bPositive;
        EEditorView View;
        FStringView Label;
    };
    const FBall Balls[] = {
        {{1.0f, 0.0f, 0.0f}, 0, true, EEditorView::Back, "X"},
        {{0.0f, 1.0f, 0.0f}, 1, true, EEditorView::Right, "Y"},
        {{0.0f, 0.0f, 1.0f}, 2, true, EEditorView::Top, "Z"},
        {{-1.0f, 0.0f, 0.0f}, 0, false, EEditorView::Front, ""},
        {{0.0f, -1.0f, 0.0f}, 1, false, EEditorView::Left, ""},
        {{0.0f, 0.0f, -1.0f}, 2, false, EEditorView::Bottom, ""},
    };
    const FVector Right = View.GetRight();
    const FVector Up = View.GetUp();
    const FVector Forward = View.GetForward();
    const float Reach = SUI::Scaled(32.0f);
    for (const FBall& Ball : Balls)
    {
        if (Ball.bPositive)
        {
            const FVector2 End = Center + FVector2{FVector::DotProduct(Ball.Axis, Right), -FVector::DotProduct(Ball.Axis, Up)} * Reach;
            Canvas.Line(Center, End, AxisColors[Ball.Color], 2.0f);
        }
    }

    // The far balls first, so the near ones cover them
    TArray<const FBall*> Order;
    for (const FBall& Ball : Balls)
    {
        Order.Add(&Ball);
    }
    Order.Sort(
        [&Forward](const FBall* Left, const FBall* RightBall)
        {
            return FVector::DotProduct(Left->Axis, Forward) > FVector::DotProduct(RightBall->Axis, Forward);
        });
    bool bOver = (Mouse - Center).Length() <= Radius;
    EEditorView Picked = View.View;
    bool bPicked = false;
    for (const FBall* Ball : Order)
    {
        const FVector2 Position = Center + FVector2{FVector::DotProduct(Ball->Axis, Right), -FVector::DotProduct(Ball->Axis, Up)} * Reach;
        const float BallRadius = SUI::Scaled(Ball->bPositive ? 8.0f : 6.0f);
        const bool bHovered = (Mouse - Position).Length() <= BallRadius;
        if (Ball->bPositive)
        {
            Canvas.FillCircle(Position, BallRadius, bHovered ? AxisColors[Ball->Color].WithAlpha(255) : AxisColors[Ball->Color].WithAlpha(230));
            const SUIFontScope Font(EUIFont::Small);
            Canvas.Text(Position - FVector2{SUI::MeasureText(Ball->Label, EUIFont::Small) * 0.5f, SUI::GetLineHeight(EUIFont::Small) * 0.5f}, Ball->Label, FColor{17, 19, 23, 255});
        }
        else
        {
            Canvas.FillCircle(Position, BallRadius, FColor{17, 19, 23, 230});
            Canvas.StrokeCircle(Position, BallRadius, AxisColors[Ball->Color], bHovered ? 2.0f : 1.5f);
        }
        if (bHovered && Canvas.WasClicked())
        {
            Picked = Ball->View;
            bPicked = true;
        }
    }
    if (bPicked)
    {
        SetView(Picked);
    }

    // Beside it, level with its middle: the view's name, which opens the view menu, then how to move on the same line
    const FString Label = FString::Format("{}{}  {}", FEditorViewCamera::GetName(View.View), View.IsOrthographic() ? " \xC2\xB7 Ortho" : "", SUI::IconText(EUIIcon::ChevronDown));
    const SUIFontScope Font(EUIFont::Text);
    const float LabelWidth = SUI::MeasureText(Label) + SUI::Scaled(16.0f);
    const float LabelHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::Scaled(6.0f);
    const FVector2 LabelMin{Center.X + Radius + SUI::Scaled(8.0f), FMath::Round(Center.Y - LabelHeight * 0.5f)};
    const bool bLabelHovered = Mouse.X >= LabelMin.X && Mouse.X <= LabelMin.X + LabelWidth && Mouse.Y >= LabelMin.Y && Mouse.Y <= LabelMin.Y + LabelHeight;
    Canvas.FillRect(LabelMin, LabelMin + FVector2{LabelWidth, LabelHeight}, bLabelHovered ? Colors.Hover : FColor{12, 14, 17, 205}, SUI::Scaled(3.0f));
    Canvas.StrokeRect(LabelMin, LabelMin + FVector2{LabelWidth, LabelHeight}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    Canvas.Text(LabelMin + FVector2{SUI::Scaled(8.0f), SUI::Scaled(3.0f)}, Label, Colors.Text);
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        Canvas.Text({LabelMin.X + LabelWidth + SUI::Scaled(8.0f), FMath::Round(LabelMin.Y + (LabelHeight - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f)}, View.IsOrthographic() ? "drag: pan \xC2\xB7 wheel: zoom" : "drag: orbit \xC2\xB7 wheel: zoom", Colors.TextFaint);
    }
    if (bLabelHovered && Canvas.WasClicked())
    {
        SUI::OpenPopupMenu("Viewport.Views");
    }
    bOver = bOver || bLabelHovered;
    if (SUI::BeginPopupMenu("Viewport.Views"))
    {
        for (const EEditorView Choice : ViewportViews)
        {
            const FString Name = Choice == EEditorView::Perspective ? FString("Perspective") : FString::Format("{} (orthographic)", FEditorViewCamera::GetName(Choice));
            if (SUI::MenuItem(Name, FEditorViewCamera::GetShortcut(Choice), View.View == Choice))
            {
                SetView(Choice);
            }
        }
        SUI::EndPopupMenu();
    }
    return bOver;
}

void SViewportPanel::Render(MRenderer& Renderer)
{
    if (!bDrawn || WantedPictureSize.X < 1.0f || WantedPictureSize.Y < 1.0f)
    {
        return;
    }
    bDrawn = false;

    // The picture follows the panel's size
    const FVector2 PictureSize{FMath::Floor(WantedPictureSize.X), FMath::Floor(WantedPictureSize.Y)};
    if (!Picture.IsValid() || Picture->GetSize().X != PictureSize.X || Picture->GetSize().Y != PictureSize.Y)
    {
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateRenderTarget(PictureSize);
        if (Created.IsError())
        {
            return;
        }
        Picture = Created.StealValue();
    }

    MApplication& Application = Editor.GetApplication();
    MWorld& World = Editor.GetShownWorld();
    Renderer.SetRenderTarget(Picture.Get());
    if (MGame* const Game = Editor.GetGame())
    {
        // The game as it draws itself: its camera, its backdrop, the sprites and its overlay.
        // While paused, edits in Details show at once
        if (Editor.IsPaused())
        {
            World.RefreshTransforms();
        }
        const float Alpha = Editor.IsPaused() ? 1.0f : Application.GetFixedStepAlpha();
        Renderer.Clear(Renderer.GetClearColor());
        Renderer.SetCamera(FCamera2D());
        WorldRenderer->ApplyCamera(World, Renderer, Alpha);
        Game->OnRenderBackground(Renderer);
        WorldRenderer->DrawSprites(World, Renderer, Alpha);
        if (const MDebugDraw* const Debug = Application.GetSession().GetSubsystem<MDebugDraw>())
        {
            WorldRenderer->DrawDebug(World, Renderer, Alpha, *Debug);
        }
        Game->OnRender(Renderer);
        PlayCamera = Renderer.GetCamera();
        DrawnSprites = 0;
        World.Each<FSpriteComponent>(
            [this](FEntity, FSpriteComponent& Sprite)
            {
                DrawnSprites += Sprite.bVisible ? 1 : 0;
            });
        const FUIColors& Colors = SUI::GetStyle().Colors;
        if (const FEntity Selected = Editor.GetSelection(); Selected.IsValid() && Selected.Has<FTransformComponent>())
        {
            Renderer.DrawWorldCircle(FTopDownPlane::ToPlane(Selected.Get<FTransformComponent>().World.Location), 9.0f * SUI::GetPixelDensity() / PlayCamera.PixelsPerCentimeter, Colors.Accent);
        }
        Renderer.SetRenderTarget(nullptr);
        return;
    }

    // The edit world as the view sees it: the grid, then the sprites in the view mode
    World.RefreshTransforms();
    const FEntity SceneSettings = FScene::FindSettings(World);
    Renderer.Clear(SceneSettings.IsValid() ? SceneSettings.Get<FSceneSettingsComponent>().Background : SUI::GetStyle().Colors.Base);
    Renderer.SetCamera(FCamera2D());
    if (bShowGrid)
    {
        DrawGrid(Renderer, PictureSize);
    }
    const TArray<FSpriteQuad> Quads = bShowSprites ? GatherSprites(World, PictureSize) : TArray<FSpriteQuad>();
    DrawnSprites = Quads.Num();
    static constexpr int32 Indices[] = {0, 1, 2, 0, 2, 3};
    static constexpr FVector2 Coordinates[] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    for (int32 Index = 0; Index < Quads.Num(); ++Index)
    {
        const FSpriteQuad& Quad = Quads[Index];
        if (Quad.bBehind)
        {
            continue;
        }
        if (Mode == EViewMode::Wireframe)
        {
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Renderer.DrawLine(Quad.Corners[Corner], Quad.Corners[(Corner + 1) % 4], Quad.Tint.WithAlpha(255), 1.0f);
            }
            continue;
        }

        // Lighting draws light without color; complexity colors each sprite by how many others it covers
        FColor Color = Quad.Tint;
        const MTexture* Texture = Quad.Texture;
        if (Mode == EViewMode::Lighting)
        {
            Color = FColor{185, 191, 202, 255};
            Texture = nullptr;
        }
        else if (Mode == EViewMode::Complexity)
        {
            int32 Covered = 0;
            for (int32 Other = 0; Other < Index; ++Other)
            {
                FVector2 Min = Quads[Other].Corners[0], Max = Quads[Other].Corners[0];
                for (const FVector2& Corner : Quads[Other].Corners)
                {
                    Min = FVector2{FMath::Min(Min.X, Corner.X), FMath::Min(Min.Y, Corner.Y)};
                    Max = FVector2{FMath::Max(Max.X, Corner.X), FMath::Max(Max.Y, Corner.Y)};
                }
                const FVector2 Middle = (Quad.Corners[0] + Quad.Corners[2]) * 0.5f;
                Covered += Middle.X >= Min.X && Middle.X <= Max.X && Middle.Y >= Min.Y && Middle.Y <= Max.Y ? 1 : 0;
            }
            Color = FColor::FromHsv(120.0f * (1.0f - FMath::Min(static_cast<float>(Covered) / 3.0f, 1.0f)), 0.65f, 0.55f);
            Texture = nullptr;
        }
        FRenderVertex Vertices[4];
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            Vertices[Corner] = {Quad.Corners[Corner], Color, Coordinates[Corner]};
        }
        Renderer.DrawTriangles(Texture, Vertices, Indices);
    }
    Renderer.SetRenderTarget(nullptr);
}

TArray<SViewportPanel::FSpriteQuad> SViewportPanel::GatherSprites(MWorld& World, FVector2 PictureSize)
{
    // Each sprite lies on its plane: the texture's width along the entity's forward axis, as the world renderer draws it
    TArray<FSpriteQuad> Quads;
    World.Each<FSpriteComponent, FTransformComponent>(
        [&](FEntity Entity, FSpriteComponent& Sprite, FTransformComponent& Transform)
        {
            if (!Sprite.bVisible || (!Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
            {
                return;
            }
            const FVector2 Center = FTopDownPlane::ToPlane(Transform.World.Location);
            const float Angle = FTopDownPlane::ToPlaneAngle(Transform.World.Rotation);
            const FVector2 U = FVector2::FromAngle(Angle) * (Sprite.Size.X * Transform.World.Scale.X * 0.5f);
            const FVector2 V = FVector2::FromAngle(Angle - FMath::Pi * 0.5f) * (Sprite.Size.Y * Transform.World.Scale.Y * 0.5f);
            const FVector2 PlaneCorners[] = {Center - U - V, Center + U - V, Center + U + V, Center - U + V};
            FSpriteQuad Quad{.Entity = Entity, .Texture = Sprite.Texture.IsValid() ? WorldRenderer->FindTexture(Sprite.Texture) : nullptr, .Tint = Sprite.Tint, .DrawOrder = Sprite.DrawOrder};
            if (!Entity.IsActive())
            {
                // An entity that is off shows faintly in the editor, so it can still be found
                Quad.Tint.A = static_cast<uint8>(Quad.Tint.A / 4);
            }
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const FViewPoint Point = View.Project(FTopDownPlane::FromPlane(PlaneCorners[Index], Transform.World.Location.Z), PictureSize);
                Quad.Corners[Index] = Point.Screen;
                Quad.bBehind = Quad.bBehind || Point.Depth <= 1.0f;
                Quad.Depth += Point.Depth * 0.25f;
            }
            Quads.Add(Quad);
        });

    // Seen from above or below, the draw order decides; from the side, the farthest goes first
    const bool bFromAbove = View.View == EEditorView::Top || View.View == EEditorView::Bottom;
    Quads.Sort(
        [bFromAbove](const FSpriteQuad& Left, const FSpriteQuad& Right)
        {
            if (bFromAbove || FMath::Abs(Left.Depth - Right.Depth) < 0.5f)
            {
                return Left.DrawOrder != Right.DrawOrder ? Left.DrawOrder < Right.DrawOrder : Left.Entity.GetNumber() < Right.Entity.GetNumber();
            }
            return Left.Depth > Right.Depth;
        });
    return Quads;
}

void SViewportPanel::DrawGrid(MRenderer& Renderer, FVector2 PictureSize) const
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    if (View.IsOrthographic())
    {
        // Lines along the picture's right and up, a meter apart, or ten when meters would be too close
        const float Spacing = View.PixelsPerCentimeter * 100.0f >= 12.0f ? 100.0f : 1000.0f;
        const FVector Right = View.GetRight();
        const FVector Up = View.GetUp();
        const float CenterRight = FVector::DotProduct(View.Target, Right);
        const float CenterUp = FVector::DotProduct(View.Target, Up);
        const float HalfWidth = PictureSize.X * 0.5f / View.PixelsPerCentimeter;
        const float HalfHeight = PictureSize.Y * 0.5f / View.PixelsPerCentimeter;
        const auto AxisColor = [](const FVector& Direction)
        {
            const FVector Magnitude{FMath::Abs(Direction.X), FMath::Abs(Direction.Y), FMath::Abs(Direction.Z)};
            const int32 Index = Magnitude.X >= Magnitude.Y && Magnitude.X >= Magnitude.Z ? 0 : (Magnitude.Y >= Magnitude.Z ? 1 : 2);
            return AxisColors[Index].WithAlpha(150);
        };
        for (float Value = FMath::Floor((CenterRight - HalfWidth) / Spacing) * Spacing; Value <= CenterRight + HalfWidth; Value += Spacing)
        {
            const float X = PictureSize.X * 0.5f + (Value - CenterRight) * View.PixelsPerCentimeter;
            Renderer.FillRect({X, 0.0f}, {1.0f, PictureSize.Y}, FMath::Abs(Value) < 0.5f ? AxisColor(Up) : Colors.LineSoft);
        }
        for (float Value = FMath::Floor((CenterUp - HalfHeight) / Spacing) * Spacing; Value <= CenterUp + HalfHeight; Value += Spacing)
        {
            const float Y = PictureSize.Y * 0.5f - (Value - CenterUp) * View.PixelsPerCentimeter;
            Renderer.FillRect({0.0f, Y}, {PictureSize.X, 1.0f}, FMath::Abs(Value) < 0.5f ? AxisColor(Right) : Colors.LineSoft);
        }
        return;
    }

    // The ground around the target, in perspective: lines two meters apart, the axes in their colors
    const float Spacing = 200.0f;
    const float Extent = 2400.0f;
    const float BaseX = FMath::Round(View.Target.X / Spacing) * Spacing;
    const float BaseY = FMath::Round(View.Target.Y / Spacing) * Spacing;
    for (float Offset = -Extent; Offset <= Extent; Offset += Spacing)
    {
        const FViewPoint A0 = View.Project({BaseX - Extent, BaseY + Offset, 0.0f}, PictureSize);
        const FViewPoint A1 = View.Project({BaseX + Extent, BaseY + Offset, 0.0f}, PictureSize);
        if (A0.Depth > 5.0f && A1.Depth > 5.0f)
        {
            Renderer.DrawLine(A0.Screen, A1.Screen, FMath::Abs(BaseY + Offset) < 0.5f ? AxisColors[0].WithAlpha(150) : Colors.LineSoft);
        }
        const FViewPoint B0 = View.Project({BaseX + Offset, BaseY - Extent, 0.0f}, PictureSize);
        const FViewPoint B1 = View.Project({BaseX + Offset, BaseY + Extent, 0.0f}, PictureSize);
        if (B0.Depth > 5.0f && B1.Depth > 5.0f)
        {
            Renderer.DrawLine(B0.Screen, B1.Screen, FMath::Abs(BaseX + Offset) < 0.5f ? AxisColors[1].WithAlpha(150) : Colors.LineSoft);
        }
    }
}

FEntity SViewportPanel::PickEntity(MWorld& World, FVector2 Screen)
{
    // The sprite on top under the point; otherwise the marker nearest to it
    const TArray<FSpriteQuad> Quads = GatherSprites(World, WantedPictureSize);
    for (int32 Index = Quads.Num() - 1; Index >= 0; --Index)
    {
        const FSpriteQuad& Quad = Quads[Index];
        if (Quad.bBehind)
        {
            continue;
        }
        bool bInside = true;
        float Sign = 0.0f;
        for (int32 Corner = 0; Corner < 4 && bInside; ++Corner)
        {
            const FVector2 Edge = Quad.Corners[(Corner + 1) % 4] - Quad.Corners[Corner];
            const FVector2 ToPoint = Screen - Quad.Corners[Corner];
            const float Cross = Edge.X * ToPoint.Y - Edge.Y * ToPoint.X;
            if (FMath::Abs(Cross) < 1.0e-3f)
            {
                continue;
            }
            bInside = Sign == 0.0f || (Cross > 0.0f) == (Sign > 0.0f);
            Sign = Cross;
        }
        if (bInside)
        {
            return Quad.Entity;
        }
    }
    const float Reach = 9.0f * SUI::GetPixelDensity();
    FEntity Best;
    float BestDistance = Reach;
    World.Each<FTransformComponent>(
        [&](FEntity Entity, FTransformComponent& Transform)
        {
            if (Editor.IsHiddenInEditor(Entity))
            {
                return;
            }
            const FViewPoint Point = View.Project(Transform.World.Location, WantedPictureSize);
            const float Distance = (Point.Screen - Screen).Length();
            if (Point.Depth > 0.0f && Distance <= BestDistance)
            {
                Best = Entity;
                BestDistance = Distance;
            }
        });
    return Best;
}
