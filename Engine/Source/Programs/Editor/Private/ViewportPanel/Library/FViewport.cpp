#include "ViewportPanel/Library/FViewport.h"

#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Documents/MEditorDocument.h"
#include "FileSystem/Library/FPath.h"
#include "Flipbooks/Components/FlipbookComponents.h"
#include "Flipbooks/Library/FFlipbooks.h"
#include "Input/MInput.h"
#include "MEditor.h"
#include "Physics2D/Debug/FPhysics2DDebug.h"
#include "Physics3D/Debug/FPhysics3DDebug.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MTexture.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "Scenes/Library/FScene.h"
#include "Scenes/MSceneDocument.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "World/FScenePlane.h"

#include <cfloat>

// The snaps
static constexpr float SnapLocation = 16.0f;
static constexpr float SnapRotationDegrees = 15.0f;
static constexpr float SnapScale = 0.25f;

// The length of a gizmo handle, and how near the mouse must be to take it, in UI pixels
static constexpr float HandleLength = 72.0f;
static constexpr float HandleReach = 7.0f;

// The view modes, as the command and the bar name them
static constexpr FStringView ViewModeNames[] = {"Lit", "Unlit", "Wireframe"};

// What holds back the commands' keys while the view flies
static constexpr FStringView FlyBlock = "Viewport.Fly";

// The longest frame a flight moves for, so a stall does not throw the view far, in seconds
static constexpr float LongestFlightStep = 0.1f;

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

// The shown things, as the setting names them, and their labels
static constexpr FStringView ShowNames[] = {"Grid", "Sprites", "Icons", "CameraFrames", "Bounds"};
static constexpr FStringView ShowLabels[] = {"Grid", "Sprites", "Icons", "Camera frames", "Bounds"};

// The steps the public functions share
class FViewportSteps final
{
public: // Functions
    FViewportSteps() = delete;

    /** Where Location shows on the canvas, in UI pixels */
    [[nodiscard]] static FCameraPoint ToCanvas(const FViewportData& Data, const FVector& Location)
    {
        FCameraPoint Point = Data.View.Project(Location, Data.PictureSize);
        Point.Screen = Point.Screen / Data.Density;
        return Point;
    }

    /** The shown thing at Index, as a flag of Data */
    [[nodiscard]] static bool& GetShown(FViewportData& Data, int32 Index)
    {
        bool* const Flags[] = {&Data.bShowGrid, &Data.bShowSprites, &Data.bShowIcons, &Data.bShowCameraFrames, &Data.bShowBounds};
        return *Flags[FMath::Clamp(Index, 0, 4)];
    }

    /** Saves the shown things in the user's settings */
    static void SaveShown(FViewportData& Data, MEditor& Editor)
    {
        TArray<FString> Shown;
        for (int32 Index = 0; Index < 5; ++Index)
        {
            if (GetShown(Data, Index))
            {
                Shown.Add(FString(ShowNames[Index]));
            }
        }
        Editor.GetApplication().SetUserSetting("editor.ViewportShow", FString::Join(Shown, ","));
    }

    /** The entity under the picture point Screen, in its pixels: in perspective a light's or a camera's badge, then the sprite on top, the nearest mesh, otherwise the nearest marker */
    [[nodiscard]] static MEntity Pick(FViewportData& Data, MEditor& Editor, FVector2 Screen)
    {
        if (!Data.View.IsOrthographic() && Data.bShowIcons)
        {
            if (const MEntity Badge = FViewportScene::PickBadge(Data, Editor, Screen); Badge.IsValid())
            {
                return Badge;
            }
        }
        const TArray<FSpriteQuad> Quads = FViewport::GatherSprites(Data, Editor, [](FAssetId) { return static_cast<const MTexture*>(nullptr); });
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
        if (const FMeshHit Hit = FViewportScene::PickMesh(Data, Editor, Screen); Hit.Entity.IsValid())
        {
            return Hit.Entity;
        }
        const float Reach = 9.0f * Data.Density;
        MEntity Best;
        float BestDistance = Reach;
        Editor.GetShownWorld().Each<FTransformComponent>(
            [&](MEntity Entity, const FTransformComponent& Transform)
            {
                if (Editor.IsHiddenInEditor(Entity))
                {
                    return;
                }
                const FCameraPoint Point = Data.View.Project(Transform.World.Location, Data.PictureSize);
                const float Distance = (Point.Screen - Screen).Length();
                if (Point.Depth > 0.0f && Distance <= BestDistance)
                {
                    Best = Entity;
                    BestDistance = Distance;
                }
            });
        return Best;
    }

    /** Moves the perspective view: the right button held looks around and flies with W, A, S, D, Q and E, faster with Shift, and the wheel then sets the speed; Alt and the left button orbit; the middle button pans; the wheel zooms */
    static void Navigate(FViewportData& Data, MEditor& Editor, const FViewportInput& Input)
    {
        const FVector2 Delta = Input.Delta * Data.Density;
        const double Now = Editor.GetApplication().GetRunSeconds();
        if (Input.bDraggingRight)
        {
            if (!Data.bFlying)
            {
                Data.bFlying = true;
                Data.bFlew = false;
                Data.FlySeconds = Now;
                Editor.AddShortcutBlock(FlyBlock);
            }
            const MInput& Keys = Editor.GetApplication().GetInput();
            const auto Axis = [&Keys](EKey Positive, EKey Negative)
            {
                return (Keys.IsKeyDown(Positive) ? 1.0f : 0.0f) - (Keys.IsKeyDown(Negative) ? 1.0f : 0.0f);
            };
            const FVector Move{Axis(EKey::W, EKey::S), Axis(EKey::D, EKey::A), Axis(EKey::E, EKey::Q)};
            const float Seconds = FMath::Min(static_cast<float>(Now - Data.FlySeconds), LongestFlightStep);
            Data.FlySeconds = Now;
            if (Move.LengthSquared() > 0.0f)
            {
                const bool bFast = Keys.IsKeyDown(EKey::LeftShift) || Keys.IsKeyDown(EKey::RightShift);
                Data.View.Fly(Move.GetSafeNormal() * (bFast ? 3.0f : 1.0f), Seconds);
                Data.bFlew = true;
            }
            if (Delta.X != 0.0f || Delta.Y != 0.0f)
            {
                Data.View.Look(Delta);
            }
            if (Input.Wheel != 0.0f)
            {
                Data.View.ChangeFlySpeed(Input.Wheel);
                Data.bFlew = true;
            }
            return;
        }
        StopFlying(Data, Editor);
        Data.bOrbiting = Input.bDraggingLeft && (Data.bOrbiting || Input.bAlt);
        if (Data.bOrbiting)
        {
            Data.View.Orbit(Delta);
        }
        if (Input.bDraggingMiddle)
        {
            Data.View.Pan(Delta, Data.PictureSize);
        }
        if (Input.Wheel != 0.0f)
        {
            Data.View.Zoom(Input.Wheel, Input.Mouse * Data.Density, Data.PictureSize);
        }
    }

    /** Ends a flight, letting the commands' keys run again */
    static void StopFlying(FViewportData& Data, MEditor& Editor)
    {
        if (Data.bFlying)
        {
            Data.bFlying = false;
            Editor.RemoveShortcutBlock(FlyBlock);
        }
    }

    /** The entity nearest the picture point Mouse while the game plays, through the game's camera */
    [[nodiscard]] static MEntity PickInPlay(const FViewportData& Data, MEditor& Editor, FVector2 Mouse)
    {
        MEntity Best;
        if (!Data.PlayView.IsSet())
        {
            return Best;
        }
        const FCameraView& View = Data.PlayView.GetValue();
        const FVector2 Size = Data.PictureSize / Data.Density;
        const FVector2 Point = Mouse / Data.Density;
        float BestDistance = 0.0f;
        Editor.GetShownWorld().Each<FTransformComponent>(
            [&](MEntity Entity, const FTransformComponent& Transform)
            {
                const FCameraPoint OnScreen = View.Project(Transform.World.Location, Size);
                if (OnScreen.Depth <= 0.0f)
                {
                    return;
                }
                // Points per centimeter at the entity's depth
                const float Scale = View.bOrthographic ? View.PixelsPerCentimeter : Size.Y * View.FocalPerHeight / OnScreen.Depth;
                const float Distance = (Point - OnScreen.Screen).Length();
                float Radius = 9.0f;
                if (const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>())
                {
                    Radius = FMath::Max(Radius, FMath::Max(Sprite->Size.X, Sprite->Size.Y) * 0.5f * Scale);
                }
                if (Distance <= Radius && (!Best.IsValid() || Distance < BestDistance))
                {
                    Best = Entity;
                    BestDistance = Distance;
                }
            });
        return Best;
    }

    /** A debug shape on Plane, as lines on the canvas */
    static void AddShape(TArray<FOverlayLine>& Lines, const FViewportData& Data, const FScenePlane& Plane, const FDebugShape& Shape)
    {
        TArray<FVector> Points;
        const FVector2 Center = Plane.ToPlane(Shape.From);
        switch (Shape.Kind)
        {
        case EDebugShape::Line:
        case EDebugShape::Line3D:
            Points = {Shape.From, Shape.To};
            break;
        case EDebugShape::Point3D:
        {
            // A small square around the point, on the canvas
            const FCameraPoint At = ToCanvas(Data, Shape.From);
            if (At.Depth > 0.0f)
            {
                const float Half = Shape.Thickness * 0.5f;
                const FVector2 Corners[] = {At.Screen + FVector2{-Half, -Half}, At.Screen + FVector2{Half, -Half}, At.Screen + FVector2{Half, Half}, At.Screen + FVector2{-Half, Half}};
                for (int32 Index = 0; Index < 4; ++Index)
                {
                    Lines.Add({.From = Corners[Index], .To = Corners[(Index + 1) % 4], .Color = Shape.Color, .Width = 1.0f});
                }
            }
            break;
        }
        case EDebugShape::Circle:
            for (int32 Index = 0; Index <= 32; ++Index)
            {
                Points.Add(Plane.FromPlane(Center + FVector2::FromAngle(2.0f * FMath::Pi * static_cast<float>(Index) / 32.0f) * Shape.Radius, Plane.GetDepth(Shape.From)));
            }
            break;
        case EDebugShape::Box:
        {
            const FVector2 Along = FVector2::FromAngle(Plane.ToPlaneAngle(Shape.Rotation)) * (Shape.Size.X * 0.5f);
            const FVector2 Across = FVector2{-Along.Y, Along.X}.GetSafeNormal() * (Shape.Size.Y * 0.5f);
            for (const FVector2 Corner : {Center + Along + Across, Center - Along + Across, Center - Along - Across, Center + Along - Across, Center + Along + Across})
            {
                Points.Add(Plane.FromPlane(Corner, Plane.GetDepth(Shape.From)));
            }
            break;
        }
        case EDebugShape::Text:
            break;
        }
        for (int32 Index = 1; Index < Points.Num(); ++Index)
        {
            const FCameraPoint From = ToCanvas(Data, Points[Index - 1]);
            const FCameraPoint To = ToCanvas(Data, Points[Index]);
            if (From.Depth > 0.0f && To.Depth > 0.0f)
            {
                Lines.Add({.From = From.Screen, .To = To.Screen, .Color = Shape.Color, .Width = 1.0f});
            }
        }
    }
};

FColor FViewport::GetAxisColor(int32 Axis)
{
    return FViewportGizmo::GetAxisColor(Axis);
}

void FViewport::Start(FViewportData& Data, MEditor& Editor)
{
    // The shown things last between runs
    Data.ShowSetting = Editor.GetApplication().GetSettings().Register<FString>(
        {.Name = "editor.ViewportShow", .Description = "What the editor's viewport shows: Grid, Sprites, Icons, CameraFrames, Bounds"}, FString("Grid,Sprites,Icons,CameraFrames,Bounds"));
    const FString& Shown = Data.ShowSetting.Get();
    for (int32 Index = 0; Index < 5; ++Index)
    {
        FViewportSteps::GetShown(Data, Index) = Shown.Contains(ShowNames[Index]);
    }

    // The layout and the bookmarks last between runs
    Data.BookmarkSetting = Editor.GetApplication().GetSettings().Register<FString>({.Name = "editor.ViewBookmarks", .Description = "The viewport's bookmarks of every scene"}, FString());
    const TSetting<int32> PaneSetting = Editor.GetApplication().GetSettings().Register<int32>({.Name = "editor.ViewportPanes", .Description = "How many panes the viewport shows: 1, 2 or 4"}, 1);
    Data.Layout = PaneSetting.Get() >= 4 ? EViewportLayout::Four : (PaneSetting.Get() == 2 ? EViewportLayout::Two : EViewportLayout::One);
    while (Data.Panes.Num() < GetPaneCount(Data))
    {
        static constexpr EEditorView FirstViews[] = {EEditorView::Top, EEditorView::Front, EEditorView::Right, EEditorView::Perspective};
        FViewportPane Pane;
        Pane.View.View = GetPaneCount(Data) == 2 && Data.Panes.Num() == 1 ? EEditorView::Front : FirstViews[Data.Panes.Num()];
        Data.Panes.Add(Pane);
    }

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
            .Run = [&Data, ToolToSet](const MCommandArguments&) -> TResult<FCommandResult>
            {
                SetTool(Data, ToolToSet);
                return FCommandResult{};
            },
        });
    }
    Commands.Register({
        .Id = "view.mode",
        .Title = "View Mode",
        .Category = "Viewport",
        .Description = "Chooses how the viewport draws the scene: Lit, Unlit or Wireframe.",
        .Inputs = {{.Name = "mode", .Type = "Lit | Unlit | Wireframe", .bRequired = true}},
        .Run = [&Data](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            for (int32 Index = 0; Index < 3; ++Index)
            {
                if (Arguments.Find("mode")->Equals(ViewModeNames[Index], ECaseSensitivity::Insensitive))
                {
                    Data.Mode = static_cast<EViewMode>(Index);
                    return FCommandResult{};
                }
            }
            return MakeError("There is no view mode '{}': use Lit, Unlit or Wireframe.", *Arguments.Find("mode"));
        },
    });
    Commands.Register({
        .Id = "view.focus",
        .Title = "Focus on Selection",
        .Category = "Viewport",
        .Description = "Moves the view so the selected entities fill it.",
        .Shortcut = "F",
        .CanRun = [&Editor]()
        { return Editor.GetSelection().IsValid() && Editor.GetSelection().Has<FTransformComponent>(); },
        .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
        {
            FocusSelection(Data, Editor);
            return FCommandResult{};
        },
    });
    Commands.Register({
        .Id = "view.plane",
        .Title = "2D Plane View",
        .Category = "Viewport",
        .Description = "Looks at the scene's 2D plane without perspective: from the top for a top-down scene, from the front for a side view.",
        .Run = [&Data, &Editor](const MCommandArguments&) -> TResult<FCommandResult>
        {
            SetPlaneView(Data, Editor);
            return FCommandResult{};
        },
    });
    Commands.Register({
        .Id = "view.space",
        .Title = "Toggle Gizmo Space",
        .Category = "Viewport",
        .Description = "Switches the gizmo's handles between the world's axes and the selection's own.",
        .Run = [&Data](const MCommandArguments&) -> TResult<FCommandResult>
        {
            ToggleSpace(Data);
            return FCommandResult{.Message = IsLocalSpace(Data) ? FString("The gizmo follows the selection's own axes.") : FString("The gizmo follows the world's axes.")};
        },
    });
    Commands.Register({
        .Id = "view.layout",
        .Title = "Viewport Layout",
        .Category = "Viewport",
        .Description = "Shows one, two or four panes, each with a view of its own; the pane last clicked takes the keys and commands.",
        .Inputs = {{.Name = "panes", .Type = "1, 2 or 4", .bRequired = true}},
        .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const FString& Panes = *Arguments.Find("panes");
            if (Panes != "1" && Panes != "2" && Panes != "4")
            {
                return MakeError("The viewport shows 1, 2 or 4 panes, not '{}'.", Panes);
            }
            SetLayout(Data, Editor, Panes == "4" ? EViewportLayout::Four : (Panes == "2" ? EViewportLayout::Two : EViewportLayout::One));
            return FCommandResult{};
        },
    });
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        Commands.Register({
            .Id = FString::Format("view.bookmark{}", Slot),
            .Title = FString::Format("Set Bookmark {}", Slot),
            .Category = "Bookmarks",
            .Description = FString::Format("Keeps the view in bookmark {} of the open scene, for this user.", Slot),
            .Shortcut = FString::Format("Ctrl Shift {}", Slot),
            .Run = [&Data, &Editor, Slot](const MCommandArguments&)
            {
                return SetBookmark(Data, Editor, Slot);
            },
        });
        Commands.Register({
            .Id = FString::Format("view.goToBookmark{}", Slot),
            .Title = FString::Format("Go to Bookmark {}", Slot),
            .Category = "Bookmarks",
            .Description = FString::Format("Moves the view to bookmark {} of the open scene.", Slot),
            .Shortcut = FString::Format("Shift {}", Slot),
            .Run = [&Data, &Editor, Slot](const MCommandArguments&)
            {
                return GoToBookmark(Data, Editor, Slot);
            },
        });
    }
    Commands.Register({
        .Id = "view.pilot",
        .Title = "Pilot Camera",
        .Category = "Viewport",
        .Description = "Looks through a camera entity: the view takes its place and size, and moving or zooming the view moves the camera, through commands that undo.",
        .Inputs = {{.Name = "entity", .Type = "entity", .Description = "The camera; left out, the selection"}},
        .CanRun = [&Editor]()
        { return !Editor.IsPlaying(); },
        .Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
        {
            const FString* const Name = Arguments.Find("entity");
            const TResult<MEntity> Found = Name != nullptr ? FWorldCommands::FindEntity(Editor.GetShownWorld(), *Name) : TResult<MEntity>(Editor.GetSelection());
            if (Found.IsError())
            {
                return Found.GetError();
            }
            if (!Found->IsValid() || !Found->Has<FCameraComponent>() || !Found->Has<FTransformComponent>())
            {
                return MakeError("Piloting needs an entity with a Camera and a Transform.");
            }
            Pilot(Data, Editor, *Found);
            return FCommandResult{.Message = FString::Format("Piloting '{}': moving the view moves it.", Found->GetName())};
        },
    });
    Commands.Register({
        .Id = "view.stopPiloting",
        .Title = "Stop Piloting",
        .Category = "Viewport",
        .Description = "Stops looking through the piloted camera; it stays where the view left it.",
        .CanRun = [&Data]()
        { return Data.Piloted.IsValid(); },
        .Run = [&Data](const MCommandArguments&) -> TResult<FCommandResult>
        {
            StopPiloting(Data);
            return FCommandResult{};
        },
    });
    for (const EEditorView ViewToSet : ViewportViews)
    {
        Commands.Register({
            .Id = FString::Format("view.{}", FString(MEditorViewCamera::GetName(ViewToSet)).ToLower()),
            .Title = FString::Format("{} View", MEditorViewCamera::GetName(ViewToSet)),
            .Category = "Viewport",
            .Description = ViewToSet == EEditorView::Perspective ? FString("Looks at the scene in perspective: the right button looks and flies, Alt and the left button orbit.")
                                                                 : FString::Format("Looks at the scene from the {}, without perspective.", FString(MEditorViewCamera::GetName(ViewToSet)).ToLower()),
            .Shortcut = FString(MEditorViewCamera::GetShortcut(ViewToSet)),
            .Run = [&Data, ViewToSet](const MCommandArguments&) -> TResult<FCommandResult>
            {
                SetView(Data, ViewToSet);
                return FCommandResult{};
            },
        });
    }
}

void FViewport::Stop(MEditor& Editor)
{
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        Editor.GetCommands().Unregister(Info.Id);
    }
    Editor.GetCommands().Unregister("view.mode");
    Editor.GetCommands().Unregister("view.focus");
    Editor.GetCommands().Unregister("view.plane");
    Editor.GetCommands().Unregister("view.space");
    Editor.GetCommands().Unregister("view.pilot");
    Editor.GetCommands().Unregister("view.layout");
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        Editor.GetCommands().Unregister(FString::Format("view.bookmark{}", Slot));
        Editor.GetCommands().Unregister(FString::Format("view.goToBookmark{}", Slot));
    }
    Editor.GetCommands().Unregister("view.stopPiloting");
    for (const EEditorView View : ViewportViews)
    {
        Editor.GetCommands().Unregister(FString::Format("view.{}", FString(MEditorViewCamera::GetName(View)).ToLower()));
    }
    Editor.GetApplication().GetSettings().Unregister("editor.ViewportShow");
    Editor.GetApplication().GetSettings().Unregister("editor.ViewBookmarks");
    Editor.GetApplication().GetSettings().Unregister("editor.ViewportPanes");
}

FVector FViewport::GetViewCenter(const FViewportData& Data)
{
    return FVector{Data.View.Target.X, Data.View.Target.Y, 0.0f};
}

void FViewport::BeginFrame(FViewportData& Data, MEditor& Editor, FVector2 Size, float Density)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    Data.PictureSize = Size * Density;
    Data.Density = Density;
    // Ejecting keeps what the game's camera showed, so the free view starts there; Simulate keeps the editor's view
    Data.bPlayCameraShown = Data.bPlayCameraShown && Editor.IsPlaying();
    if (Editor.IsEjected() != Data.bWasEjected)
    {
        Data.bWasEjected = Editor.IsEjected();
        if (Data.bWasEjected && Data.bPlayCameraShown && Data.View.IsOrthographic() && Data.PlayView.IsSet() && Data.PlayView.GetValue().bOrthographic)
        {
            Data.View.Target = Plane.FromPlane(Data.PlayView.GetValue().GetPlaneCenter(), Plane.GetDepth(Data.View.Target));
            Data.View.PixelsPerCentimeter = Data.PlayView.GetValue().PixelsPerCentimeter * Data.Density;
        }
    }
    if (Editor.GetDocumentSerial() != Data.SeenOpenCount)
    {
        Data.SeenOpenCount = Editor.GetDocumentSerial();
        SetPlaneView(Data, Editor);

        // A scene with meshes shows them in perspective: through its game camera, as the game starts, or else from above and aside
        MWorld& Shown = Editor.GetShownWorld();
        FVector MeshMin;
        FVector MeshMax;
        if (FViewportScene::HasMeshes(Shown))
        {
            Shown.RefreshTransforms();
            SetView(Data, EEditorView::Perspective);
            Data.View.Yaw = -35.0f;
            Data.View.Pitch = 30.0f;
            const MEntity GameCamera = Shown.FindViewCamera();
            if (GameCamera.IsValid() && GameCamera.Get<FCameraComponent>().Projection == ECameraProjection::Perspective)
            {
                const FTransform& Placed = GameCamera.Get<FTransformComponent>().World;
                Data.View.LookFrom(Placed.Location, Placed.Rotation.RotateVector(FVector::Forward()));
            }
            else if (FViewportScene::GetMeshBounds(Editor, Shown, MeshMin, MeshMax))
            {
                Data.View.Frame(MeshMin, MeshMax, Data.PictureSize);
            }
        }

        // A prefab of sprites is seen on its own: the view fits its sprites, with room around them
        else if (Editor.GetScene().IsPrefab())
        {
            MWorld& World = Editor.GetShownWorld();
            World.RefreshTransforms();
            FVector Min{FLT_MAX, FLT_MAX, FLT_MAX};
            FVector Max{-FLT_MAX, -FLT_MAX, -FLT_MAX};
            World.Each<FTransformComponent>([&Min, &Max](MEntity Entity, const FTransformComponent& Transform)
            {
                const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>();
                const float Half = Sprite != nullptr ? FMath::Max(Sprite->Size.X, Sprite->Size.Y) * 0.5f : 50.0f;
                const FVector Location = Transform.World.Location;
                Min = {FMath::Min(Min.X, Location.X - Half), FMath::Min(Min.Y, Location.Y - Half), FMath::Min(Min.Z, Location.Z)};
                Max = {FMath::Max(Max.X, Location.X + Half), FMath::Max(Max.Y, Location.Y + Half), FMath::Max(Max.Z, Location.Z)};
            });
            if (Min.X <= Max.X)
            {
                Data.View.Target = (Min + Max) * 0.5f;
                const float Extent = FMath::Max(FMath::Max(Max.X - Min.X, Max.Y - Min.Y), 100.0f);
                Data.View.PixelsPerCentimeter = FMath::Min(Data.PictureSize.X, Data.PictureSize.Y) * 0.4f / Extent;
            }
        }
    }
}

void FViewport::SetPlaneView(FViewportData& Data, MEditor& Editor)
{
    const MEntity SceneSettings = Editor.GetScene().GetSettings();
    const bool bSide = SceneSettings.IsValid() && SceneSettings.Get<FSceneSettingsComponent>().Plane == EScenePlane::Side;
    SetView(Data, bSide ? EEditorView::Front : EEditorView::Top);
}

void FViewport::FocusSelection(FViewportData& Data, MEditor& Editor)
{
    FVector Min;
    FVector Max;
    if (!FViewportScene::GetSelectionBounds(Editor, Min, Max))
    {
        return;
    }

    // An orthographic view keeps some of the world around a small selection, as a 2D scene expects
    if (Data.View.IsOrthographic())
    {
        static constexpr float SmallestOrthographicSize = 400.0f;
        const FVector Middle = (Min + Max) * 0.5f;
        const FVector Half{FMath::Max(Max.X - Middle.X, SmallestOrthographicSize * 0.5f), FMath::Max(Max.Y - Middle.Y, SmallestOrthographicSize * 0.5f), FMath::Max(Max.Z - Middle.Z, SmallestOrthographicSize * 0.5f)};
        Data.View.Frame(Middle - Half, Middle + Half, Data.PictureSize);
        return;
    }
    Data.View.Frame(Min, Max, Data.PictureSize);
}

bool FViewport::HandleInput(FViewportData& Data, MEditor& Editor, const FViewportInput& Input, bool bGizmo, bool bOverNavigation)
{
    const bool bPlaying = Editor.IsPlaying();
    const bool bViewingGame = Editor.IsViewingGame();
    const FVector2 Mouse = Input.Mouse * Data.Density;

    // The camera, not while the game's camera shows. Orthographic: the right or middle button pans, the wheel zooms toward the mouse
    if (bViewingGame || Data.View.IsOrthographic())
    {
        FViewportSteps::StopFlying(Data, Editor);
        Data.bOrbiting = false;
        Data.bFlew = false;
    }
    if (!bViewingGame && Data.View.IsOrthographic())
    {
        const FVector2 Delta = Input.Delta * Data.Density;
        if (Input.bDraggingRight || Input.bDraggingMiddle)
        {
            Data.View.Pan(Delta, Data.PictureSize);
        }
        if (Input.Wheel != 0.0f)
        {
            Data.View.Zoom(Input.Wheel, Mouse, Data.PictureSize);
        }
    }
    else if (!bViewingGame)
    {
        FViewportSteps::Navigate(Data, Editor, Input);
    }

    // A click picks the entity alone; with Ctrl, it joins or leaves the selection. Alt and a click orbit instead in perspective
    const bool bOrbitClick = Input.bAlt && !Data.View.IsOrthographic() && !bViewingGame;
    if (Input.bClicked && !bGizmo && !bOverNavigation && !bOrbitClick)
    {
        if (bViewingGame)
        {
            Editor.Select(FViewportSteps::PickInPlay(Data, Editor, Mouse));
        }
        else if (const MEntity Hit = FViewportSteps::Pick(Data, Editor, Mouse); Input.bCtrl)
        {
            Editor.ToggleSelected(Hit);
        }
        else
        {
            Editor.Select(Hit);
        }
    }

    // A right click without a drag opens the menu of what is under the mouse, or of the spot; not after a flight with the keys
    if (!bPlaying && Input.bRightClicked && !bOverNavigation && !Data.bFlew)
    {
        Data.ContextPoint = Data.View.UnprojectToGround(Mouse, Data.PictureSize);
        if (const MEntity Hit = FViewportSteps::Pick(Data, Editor, Mouse); Hit.IsValid() && !Editor.IsSelected(Hit))
        {
            Editor.Select(Hit);
        }
        return true;
    }
    return false;
}

bool FViewport::UpdateGizmo(FViewportData& Data, MEditor& Editor, const FViewportInput& Input)
{
    // The gizmo works on the selection in the edit world, or the play world while paused or ejected; not while the view flies or orbits
    const MEntity Entity = Editor.GetSelection();
    FTransformComponent* const Transform = Entity.IsValid() ? Entity.FindToEdit<FTransformComponent>() : nullptr;
    const bool bUsable = Transform != nullptr && Data.Tool != EViewportTool::Select && (!Editor.IsPlaying() || Editor.IsPaused() || Editor.IsEjected()) && !Data.bFlying && !Data.bOrbiting;
    if (!bUsable)
    {
        Data.Dragging = EGizmoPart::None;
        Data.Hovered = EGizmoPart::None;
        return false;
    }
    const FCameraView Camera = Data.View.GetCameraView();
    const FVector2 Mouse = Input.Mouse * Data.Density;

    // The handle under the mouse lights up, and a press on it starts a drag; Alt and a press orbit in perspective
    if (Data.Dragging == EGizmoPart::None)
    {
        const FGizmoFrame Frame = FViewportGizmo::MakeFrame(Camera, Data.PictureSize, Transform->World, Data.Space, Data.Tool, HandleLength * Data.Density);
        const TArray<FGizmoShape> Shapes = FViewportGizmo::BuildShapes(Frame, Data.Tool, Camera, Data.PictureSize, Data.Density, EGizmoPart::None);
        const bool bOrbitClick = Input.bAlt && !Data.View.IsOrthographic();
        const bool bOverPicture = Mouse.X >= 0.0f && Mouse.Y >= 0.0f && Mouse.X <= Data.PictureSize.X && Mouse.Y <= Data.PictureSize.Y;
        Data.Hovered = bOrbitClick || !bOverPicture || Input.bDraggingRight || Input.bDraggingMiddle ? EGizmoPart::None : FViewportGizmo::HitTest(Shapes, Input.Mouse, HandleReach);
        if (Input.bClicked && Data.Hovered != EGizmoPart::None)
        {
            Data.Dragging = Data.Hovered;
            Data.DragFrame = Frame;
            Data.DragEntity = Entity;
            Data.DragStart = Mouse;
            Data.DragStartWorld = Transform->World;
            Data.DragStartLocal = Transform->Local;
            Data.bDragTransaction = false;

            // A move carries the other selected entities along; one whose parent is selected too moves with its parent
            Data.DragOthers.SetNum(0);
            Data.DragOthersStart.SetNum(0);
            for (const MEntity Other : Editor.GetSelectedEntities())
            {
                bool bParentSelected = false;
                for (MEntity Parent = Other.GetParent(); Parent.IsValid(); Parent = Parent.GetParent())
                {
                    bParentSelected = bParentSelected || Editor.IsSelected(Parent);
                }
                if (Data.Tool == EViewportTool::Move && Other != Entity && !bParentSelected && Other.Has<FTransformComponent>())
                {
                    Data.DragOthers.Add(Other);
                    Data.DragOthersStart.Add(Other.Get<FTransformComponent>().World);
                }
            }
        }
    }
    if (Data.Dragging == EGizmoPart::None)
    {
        return false;
    }

    // The drag ends when the button comes up
    if (!Input.bDraggingLeft || Data.DragEntity != Entity)
    {
        if (Data.bDragTransaction)
        {
            MTransactions& Transactions = Editor.GetTransactions();
            if (Transactions.IsOpen() && Entity.IsValid())
            {
                const FTransform& Local = Entity.Get<FTransformComponent>().Local;
                const FString Reference = FWorldCommands::GetReference(Entity);
                Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", Reference, Local.Location.X, Local.Location.Y, Local.Location.Z));
                Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Rotation --value=[{}, {}, {}, {}]", Reference, Local.Rotation.X, Local.Rotation.Y, Local.Rotation.Z, Local.Rotation.W));
                Transactions.AddCommand(FString::Format("property.set --entity={} --path=Transform.Local.Scale --value=[{}, {}, {}]", Reference, Local.Scale.X, Local.Scale.Y, Local.Scale.Z));
                for (const MEntity Other : Data.DragOthers)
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
        Data.Dragging = EGizmoPart::None;
        Data.Hovered = EGizmoPart::None;
        Data.bDragTransaction = false;
        return true;
    }

    // The first move opens the transaction, while the transform is still as it was
    const FVector2 Moved = Mouse - Data.DragStart;
    if (!Data.bDragTransaction && Moved.Length() < Data.Density)
    {
        return true;
    }
    if (!Data.bDragTransaction && !Editor.IsPlaying())
    {
        static constexpr FStringView Titles[] = {"Select", "Move", "Rotate", "Scale"};
        const FString What = Data.DragOthers.IsEmpty() ? FString(Entity.GetName()) : FString::Format("{} entities", Data.DragOthers.Num() + 1);
        Editor.GetTransactions().Begin(FString::Format("{} {}", Titles[static_cast<int32>(Data.Tool)], What), EChangeSource::Editor);
        Editor.GetTransactions().Modify(Entity);
        for (const MEntity Other : Data.DragOthers)
        {
            Editor.GetTransactions().Modify(Other);
        }
        Data.bDragTransaction = true;
    }

    // The new world transform, from the drag along the handle as it was when the drag started, snapped
    const FGizmoFrame& Frame = Data.DragFrame;
    const FVector Start = Data.DragStartWorld.Location;
    const int32 AxisIndex = FViewportGizmo::GetAxisIndex(Data.Dragging);
    FTransform World = Data.DragStartWorld;
    if (Data.Tool == EViewportTool::Move)
    {
        FVector Offset = FVector::Zero();
        FVector Across = FVector::Zero();
        if (FViewportGizmo::IsAxis(Data.Dragging))
        {
            const FVector& Axis = Frame.Axes[AxisIndex];
            Offset = Axis * (FViewportGizmo::GetAxisDistance(Camera, Data.PictureSize, Start, Axis, Mouse) - FViewportGizmo::GetAxisDistance(Camera, Data.PictureSize, Start, Axis, Data.DragStart));
        }
        else
        {
            // A square moves across its plane; the middle across the plane that faces the eye
            Across = FViewportGizmo::IsPlane(Data.Dragging) ? Frame.Axes[AxisIndex] : Camera.Forward;
            const TOptional<FVector> From = FViewportGizmo::GetPlanePoint(Camera, Data.PictureSize, Start, Across, Data.DragStart);
            const TOptional<FVector> To = FViewportGizmo::GetPlanePoint(Camera, Data.PictureSize, Start, Across, Mouse);
            if (From.IsSet() && To.IsSet())
            {
                Offset = To.GetValue() - From.GetValue();
            }
        }
        World.Location = Start + Offset;

        // Snapping: along the world's axes the place lands on the snap's grid; along the selection's own, the distance moved is a whole number of steps
        if (Data.bSnapLocation)
        {
            if (Data.Space == EGizmoSpace::World)
            {
                for (int32 Index = 0; Index < 3; ++Index)
                {
                    const bool bMoves = FViewportGizmo::IsAxis(Data.Dragging) ? Index == AxisIndex : FMath::Abs((&Across.X)[Index]) < 0.99f;
                    if (bMoves)
                    {
                        (&World.Location.X)[Index] = FViewportGizmo::Snap((&World.Location.X)[Index], SnapLocation);
                    }
                }
            }
            else
            {
                FVector Snapped = Start;
                for (int32 Index = 0; Index < 3; ++Index)
                {
                    Snapped += Frame.Axes[Index] * FViewportGizmo::Snap(FVector::DotProduct(Offset, Frame.Axes[Index]), SnapLocation);
                }
                World.Location = Snapped;
            }
        }
    }
    else if (Data.Tool == EViewportTool::Rotate && FViewportGizmo::IsRing(Data.Dragging))
    {
        const FVector& Axis = Frame.Axes[AxisIndex];
        float Degrees = FMath::RadiansToDegrees(FViewportGizmo::GetRingAngle(Camera, Data.PictureSize, Start, Axis, Data.DragStart, Mouse));
        if (Data.bSnapRotation)
        {
            Degrees = FViewportGizmo::Snap(Degrees, SnapRotationDegrees);
        }
        World.Rotation = (FQuat::FromAxisAngle(Axis, FMath::DegreesToRadians(Degrees)) * Data.DragStartWorld.Rotation).GetNormalized();
    }
    else if (Data.Tool == EViewportTool::Scale)
    {
        // Scale follows the selection's own axes: a handle stretches one, a square the two along it, the middle all three
        FVector Scale = Data.DragStartLocal.Scale;
        const float Length = FMath::Max(Frame.Length, 1.0e-3f);
        if (Data.Dragging == EGizmoPart::Center)
        {
            const float Factor = FMath::Max(1.0f - Moved.Y / (100.0f * Data.Density), 0.01f);
            Scale = Data.DragStartLocal.Scale * Factor;
        }
        else if (FViewportGizmo::IsAxis(Data.Dragging))
        {
            const FVector& Axis = Frame.Axes[AxisIndex];
            const float Stretch = FViewportGizmo::GetAxisDistance(Camera, Data.PictureSize, Start, Axis, Mouse) - FViewportGizmo::GetAxisDistance(Camera, Data.PictureSize, Start, Axis, Data.DragStart);
            (&Scale.X)[AxisIndex] = (&Data.DragStartLocal.Scale.X)[AxisIndex] * FMath::Max(1.0f + Stretch / Length, 0.01f);
        }
        else if (FViewportGizmo::IsPlane(Data.Dragging))
        {
            const FVector& Across = Frame.Axes[AxisIndex];
            const FVector Diagonal = (Frame.Axes[(AxisIndex + 1) % 3] + Frame.Axes[(AxisIndex + 2) % 3]).GetSafeNormal();
            const TOptional<FVector> From = FViewportGizmo::GetPlanePoint(Camera, Data.PictureSize, Start, Across, Data.DragStart);
            const TOptional<FVector> To = FViewportGizmo::GetPlanePoint(Camera, Data.PictureSize, Start, Across, Mouse);
            if (From.IsSet() && To.IsSet())
            {
                const float Factor = FMath::Max(1.0f + FVector::DotProduct(To.GetValue() - From.GetValue(), Diagonal) / Length, 0.01f);
                for (const int32 Index : {(AxisIndex + 1) % 3, (AxisIndex + 2) % 3})
                {
                    (&Scale.X)[Index] = (&Data.DragStartLocal.Scale.X)[Index] * Factor;
                }
            }
        }
        if (Data.bSnapScale)
        {
            for (int32 Index = 0; Index < 3; ++Index)
            {
                (&Scale.X)[Index] = FMath::Max(FViewportGizmo::Snap((&Scale.X)[Index], SnapScale), SnapScale);
            }
        }
        Transform->Local.Scale = Scale;
        Transform->bTeleport = true;
        Editor.GetShownWorld().RefreshTransforms();
        return true;
    }

    // The local transform that gives that world transform under the parent
    const MEntity Parent = Entity.GetParent();
    const FTransformComponent* const ParentTransform = Parent.IsValid() ? Parent.Find<FTransformComponent>() : nullptr;
    const FTransform Local = ParentTransform != nullptr ? World.GetRelativeTo(ParentTransform->World) : World;
    Transform->Local.Location = Local.Location;
    Transform->Local.Rotation = Local.Rotation;
    Transform->bTeleport = true;

    // The others move by the same distance in the world, each under its own parent
    const FVector Moved3 = World.Location - Data.DragStartWorld.Location;
    for (int32 Index = 0; Index < Data.DragOthers.Num(); ++Index)
    {
        const MEntity Other = Data.DragOthers[Index];
        if (!Other.IsValid())
        {
            continue;
        }
        FTransform OtherWorld = Data.DragOthersStart[Index];
        OtherWorld.Location += Moved3;
        const MEntity OtherParent = Other.GetParent();
        const FTransformComponent* const OtherParentTransform = OtherParent.IsValid() ? OtherParent.Find<FTransformComponent>() : nullptr;
        FTransformComponent& OtherTransform = Other.Edit<FTransformComponent>();
        OtherTransform.Local.Location = (OtherParentTransform != nullptr ? OtherWorld.GetRelativeTo(OtherParentTransform->World) : OtherWorld).Location;
        OtherTransform.bTeleport = true;
    }
    Editor.GetShownWorld().RefreshTransforms();
    return true;
}

FSceneStripView FViewport::GetSceneStrip(const FViewportData& Data, MEditor& Editor)
{
    const MEditorViewCamera& View = Data.View;
    const FString ViewKind = View.View == EEditorView::Top ? FString("top-down \xC2\xB7 ortho") : (View.IsOrthographic() ? FString::Format("{} \xC2\xB7 ortho", FString(MEditorViewCamera::GetName(View.View)).ToLower()) : FString("3D \xC2\xB7 perspective"));
    FSceneStripView Strip{.bCanOpenOther = !Editor.IsPlaying()};
    if (const MEntity Piloted = Data.Piloted.IsValid() && !Editor.IsPlaying() ? Editor.GetShownWorld().FindById(Data.Piloted) : MEntity(); Piloted.IsValid())
    {
        Strip.Piloted = FString(Piloted.GetName());
    }
    if (const MSceneDocument& Active = Editor.GetScene(); Active.IsPrefab() && (!Editor.IsPlaying() || Editor.IsSimulatingPrefab()))
    {
        const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(FString::Format("{}/{}.{}", Active.GetReference(), Active.GetName(), MPrefabLibrary::FileExtension), Editor.GetApplication().GetAssets().GetRegistry());
        const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>();
        Strip.Prefab = {
            .Path = Active.GetReference(),
            .Id = Entry.IsOk() ? Entry->Id.ToString() : FString(),
            .bCollision = Debug != nullptr && IsCollisionShown(*Debug),
            .bPivot = Data.bShowPivot,
            .bSimulating = Editor.IsSimulatingPrefab(),
        };
    }
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    for (int32 Index = 0; Index < Documents.Num(); ++Index)
    {
        MSceneDocument& File = Documents[Index]->GetFile();
        const bool bPrefab = File.IsPrefab();
        Strip.Tabs.Add({
            .Name = File.GetName(),
            .Kind = bPrefab ? FString("prefab \xC2\xB7 isolated") : ViewKind,
            .bActive = Index == Editor.GetActiveDocument(),
            .bUnsaved = File.GetUnsavedCount() > 0,
            .bCanClose = bPrefab && !Editor.IsPlaying(),
            .Tooltip = bPrefab ? FString::Format("The prefab {}, alone, with no scene around it. Saving it updates every instance that did not change a value", File.GetReference())
                               : FString(Editor.IsPlaying() ? FStringView("The scene being played") : FStringView("The open scene; + opens another one")),
        });
    }
    return Strip;
}

int32 FViewport::GetPaneCount(const FViewportData& Data)
{
    return Data.Layout == EViewportLayout::Four ? 4 : (Data.Layout == EViewportLayout::Two ? 2 : 1);
}

void FViewport::SetLayout(FViewportData& Data, MEditor& Editor, EViewportLayout Layout)
{
    // Every pane's camera is kept, then the new panes look at what the first one does
    SelectPane(Data, 0);
    Data.Layout = Layout;
    const int32 Count = GetPaneCount(Data);
    static constexpr EEditorView NewViews[] = {EEditorView::Top, EEditorView::Front, EEditorView::Right, EEditorView::Perspective};
    while (Data.Panes.Num() < Count)
    {
        FViewportPane Pane{.View = Data.View};
        Pane.View.View = Count == 2 ? EEditorView::Front : NewViews[Data.Panes.Num()];
        Data.Panes.Add(Pane);
    }
    Data.ActivePane = FMath::Min(Data.ActivePane, Count - 1);
    SelectPane(Data, Data.ActivePane);
    Editor.GetApplication().SetUserSetting("editor.ViewportPanes", FString::Format("{}", Count));
}

void FViewport::SelectPane(FViewportData& Data, int32 Index)
{
    if (Data.Panes.IsEmpty())
    {
        Data.Panes.Add({.View = Data.View, .PictureSize = Data.PictureSize});
    }
    if (!Data.Panes.IsValidIndex(Index))
    {
        return;
    }
    Data.Panes[FMath::Clamp(Data.CurrentPane, 0, Data.Panes.Num() - 1)] = {.View = Data.View, .PictureSize = Data.PictureSize};
    Data.CurrentPane = Index;
    Data.View = Data.Panes[Index].View;
    Data.PictureSize = Data.Panes[Index].PictureSize;
}

FString FViewport::WriteViews(FViewportData& Data)
{
    SelectPane(Data, Data.ActivePane);
    TArray<FString> Parts{FString::Format("{}", GetPaneCount(Data)), FString::Format("{}", Data.ActivePane)};
    for (int32 Index = 0; Index < GetPaneCount(Data) && Index < Data.Panes.Num(); ++Index)
    {
        Parts.Add(FViewBookmarks::WriteView(Index == Data.CurrentPane ? Data.View : Data.Panes[Index].View));
    }
    return FString::Join(Parts, ";");
}

void FViewport::ReadViews(FViewportData& Data, MEditor& Editor, FStringView Text)
{
    const TArray<FString> Parts = FString(Text).Split(";", false);
    if (Parts.Num() < 3)
    {
        return;
    }
    const TOptional<int64> Count = Parts[0].ToInt64();
    const TOptional<int64> Active = Parts[1].ToInt64();
    SetLayout(Data, Editor, Count.IsSet() && Count.GetValue() >= 4 ? EViewportLayout::Four : (Count.IsSet() && Count.GetValue() == 2 ? EViewportLayout::Two : EViewportLayout::One));
    for (int32 Index = 0; Index + 2 < Parts.Num() && Index < Data.Panes.Num(); ++Index)
    {
        if (const TOptional<MEditorViewCamera> View = FViewBookmarks::ReadView(Parts[Index + 2]))
        {
            Data.Panes[Index].View = View.GetValue();
        }
    }
    Data.CurrentPane = Active.IsSet() ? FMath::Clamp(static_cast<int32>(Active.GetValue()), 0, Data.Panes.Num() - 1) : 0;
    Data.ActivePane = Data.CurrentPane;
    Data.View = Data.Panes[Data.CurrentPane].View;

    // The opened documents' first look at them would otherwise replace these views
    Data.SeenOpenCount = Editor.GetDocumentSerial();
}

TArray<FMenuItem> FViewport::BuildLayoutMenu(const FViewportData& Data)
{
    TArray<FMenuItem> Items;
    Items.Add(FMenus::Action("One Pane", static_cast<int32>(EViewportAction::SetLayout), Data.Layout == EViewportLayout::One, true, "1"));
    Items.Add(FMenus::Action("Two Panes", static_cast<int32>(EViewportAction::SetLayout), Data.Layout == EViewportLayout::Two, true, "2"));
    Items.Add(FMenus::Action("Four Panes", static_cast<int32>(EViewportAction::SetLayout), Data.Layout == EViewportLayout::Four, true, "4"));
    return Items;
}

TResult<FCommandResult> FViewport::SetBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    const MSceneDocument& Document = Editor.GetScene();
    if (Document.IsUntitled())
    {
        return MakeError("Save the scene first: bookmarks are kept by its name.");
    }
    Editor.GetApplication().SetUserSetting("editor.ViewBookmarks", FViewBookmarks::Set(Data.BookmarkSetting.Get(), Document.GetReference(), Slot, Data.View));
    return FCommandResult{.Message = FString::Format("Bookmark {} keeps this view of {}.", Slot, Document.GetName())};
}

TResult<FCommandResult> FViewport::GoToBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    const MSceneDocument& Document = Editor.GetScene();
    const TOptional<MEditorViewCamera> Saved = FViewBookmarks::Find(Data.BookmarkSetting.Get(), Document.GetReference(), Slot);
    if (!Saved.IsSet())
    {
        return MakeError("{} has no bookmark {}: Ctrl Shift {} keeps one.", Document.GetName(), Slot, Slot);
    }
    Data.View = Saved.GetValue();
    StopPiloting(Data);
    return FCommandResult{};
}

void FViewport::Pilot(FViewportData& Data, MEditor& Editor, MEntity Camera)
{
    const FCameraComponent* const Lens = Camera.IsValid() ? Camera.Find<FCameraComponent>() : nullptr;
    const FTransformComponent* const Transform = Camera.IsValid() ? Camera.Find<FTransformComponent>() : nullptr;
    if (Lens == nullptr || Transform == nullptr || Editor.IsPlaying())
    {
        return;
    }

    // A camera of the 2D plane looks down it: the view looks from the same side, with its size on the picture's shorter side
    if (!Data.View.IsOrthographic())
    {
        SetView(Data, EEditorView::Top);
    }
    Data.View.Target = Transform->World.Location;
    Data.Piloted = Camera.GetId();
    Data.bPilotFit = true;
    Data.PilotTarget = Data.View.Target;
    Data.PilotPixels = Data.View.PixelsPerCentimeter;
}

void FViewport::UpdatePilot(FViewportData& Data, MEditor& Editor, bool bDragging)
{
    if (!Data.Piloted.IsValid())
    {
        return;
    }
    // Piloting looks down the 2D plane: a view switched to perspective lets the camera go
    const MEntity Camera = Editor.IsPlaying() ? MEntity() : Editor.GetShownWorld().FindById(Data.Piloted);
    if (!Camera.IsValid() || !Camera.Has<FCameraComponent>() || !Camera.Has<FTransformComponent>() || !Data.View.IsOrthographic())
    {
        StopPiloting(Data);
        return;
    }
    // The zoom fits the camera's size once the picture has a size
    if (const float Shorter = FMath::Min(Data.PictureSize.X, Data.PictureSize.Y); Data.bPilotFit && Shorter > 0.0f)
    {
        Data.View.PixelsPerCentimeter = Shorter / Camera.Get<FCameraComponent>().ViewSize;
        Data.PilotPixels = Data.View.PixelsPerCentimeter;
        Data.bPilotFit = false;
    }
    const bool bMoved = (Data.View.Target - Data.PilotTarget).Length() > 0.01f;
    const bool bZoomed = !Data.bPilotFit && FMath::Abs(Data.View.PixelsPerCentimeter - Data.PilotPixels) > Data.PilotPixels * 0.0001f;
    if (bDragging || (!bMoved && !bZoomed))
    {
        return;
    }

    // The camera's own place is relative to its parent's
    const FString Reference = FWorldCommands::GetReference(Camera);
    if (bMoved)
    {
        const MEntity Parent = Camera.GetParent();
        const FVector Local = Data.View.Target - (Parent.IsValid() && Parent.Has<FTransformComponent>() ? Parent.Get<FTransformComponent>().World.Location : FVector::Zero());
        (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Transform.Local.Location").Set("value", FString::Format("[{}, {}, {}]", Local.X, Local.Y, Local.Z)));
    }
    if (bZoomed && Data.View.PixelsPerCentimeter > 0.0f && FMath::Min(Data.PictureSize.X, Data.PictureSize.Y) > 0.0f)
    {
        const float ViewSize = FMath::Min(Data.PictureSize.X, Data.PictureSize.Y) / Data.View.PixelsPerCentimeter;
        (void)Editor.RunCommand("property.set", MCommandArguments().Set("entity", Reference).Set("path", "Camera.ViewSize").Set("value", FString::Format("{}", ViewSize)));
    }
    Data.PilotTarget = Data.View.Target;
    Data.PilotPixels = Data.View.PixelsPerCentimeter;
}

void FViewport::BrowseToPrefab(MEditor& Editor)
{
    const MSceneDocument& Active = Editor.GetScene();
    if (Active.IsPrefab())
    {
        (void)Editor.RunCommand("content.browse", MCommandArguments().Set("asset", FString::Format("{}/{}.{}", Active.GetReference(), Active.GetName(), MPrefabLibrary::FileExtension)));
    }
}

void FViewport::ToggleCollision(MEditor& Editor)
{
    if (MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>())
    {
        // Still colliders, moving bodies and triggers together
        const bool bShow = !IsCollisionShown(*Debug);
        for (const FStringView Category : {FPhysics2DDebug::Colliders, FPhysics2DDebug::Bodies, FPhysics2DDebug::Triggers})
        {
            Debug->SetShown(Category, bShow);
        }
    }
}

bool FViewport::IsCollisionShown(const MDebugDraw& Debug)
{
    return Debug.IsShown(FPhysics2DDebug::Colliders) || Debug.IsShown(FPhysics2DDebug::Bodies);
}

void FViewport::ActivateDocument(MEditor& Editor, int32 Index)
{
    if (!Editor.IsPlaying())
    {
        Editor.ActivateDocument(Index);
    }
}

bool FViewport::RequestClose(FViewportData& Data, MEditor& Editor, int32 Index)
{
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    if (Index <= 0 || !Documents.IsValidIndex(Index))
    {
        return false;
    }
    if (Documents[Index]->GetFile().GetUnsavedCount() > 0)
    {
        Data.PendingClose = Index;
        return true;
    }
    Editor.CloseDocument(Index);
    return false;
}

void FViewport::ConfirmClose(FViewportData& Data, MEditor& Editor, bool bClose)
{
    if (bClose)
    {
        Editor.CloseDocument(Data.PendingClose);
    }
    Data.PendingClose = -1;
}

FString FViewport::GetPendingCloseName(const FViewportData& Data, MEditor& Editor)
{
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    return Documents.IsValidIndex(Data.PendingClose) ? Documents[Data.PendingClose]->GetFile().GetName() : FString();
}

void FViewport::OpenOtherScene(MEditor& Editor)
{
    FSceneDialogs::ShowOpen(Editor);
}

TArray<FViewportToolView> FViewport::GetTools(const FViewportData& Data)
{
    TArray<FViewportToolView> Tools;
    for (const FViewportToolInfo& Info : ViewportTools)
    {
        Tools.Add({.Tool = Info.Tool, .Icon = Info.Icon, .bChosen = Data.Tool == Info.Tool, .Tooltip = FString::Format("{} ({})", Info.Title, Info.Key)});
    }
    return Tools;
}

bool FViewport::IsSnapping(const FViewportData& Data, int32 Snap)
{
    return Snap == 0 ? Data.bSnapLocation : (Snap == 1 ? Data.bSnapRotation : Data.bSnapScale);
}

void FViewport::ToggleSnap(FViewportData& Data, int32 Snap)
{
    bool& bSnap = Snap == 0 ? Data.bSnapLocation : (Snap == 1 ? Data.bSnapRotation : Data.bSnapScale);
    bSnap = !bSnap;
}

TArray<FMenuItem> FViewport::BuildShowMenu(const FViewportData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    FViewportData& Flags = const_cast<FViewportData&>(Data);
    for (int32 Index = 0; Index < 5; ++Index)
    {
        Items.Add(FMenus::Action(ShowLabels[Index], static_cast<int32>(EViewportAction::ToggleShow), FViewportSteps::GetShown(Flags, Index), true, ShowNames[Index]));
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
                Items.Add(FMenus::Header(Group));
            }
            FMenuItem Item = FMenus::Action(Category.Label, static_cast<int32>(EViewportAction::ToggleDebug), Debug->IsShown(Category.Name), true, Category.Name);
            Item.Tooltip = FString::Format("show {}", Category.Name);
            Items.Add(MoveTemp(Item));
        }
    }
    return Items;
}

FString FViewport::DescribeDrop(const FViewportData& Data, MEditor& Editor, FStringView Payload)
{
    // The editor's view takes what can be placed; the game's camera does not
    (void)Data;
    const FAssetEntry* const Entry = FAssetPlacement::FindDragged(Editor, Payload);
    if (Entry == nullptr || Editor.IsViewingGame() || !FAssetPlacement::CanPlace(Editor, *Entry))
    {
        return FString();
    }
    return FString::Format("Place {}", FPath::GetFileName(Entry->SourcePath));
}

void FViewport::Drop(const FViewportData& Data, MEditor& Editor, FStringView Payload, FVector2 Mouse)
{
    // On the plane, or the ground in perspective, under the mouse
    if (const FAssetEntry* const Entry = FAssetPlacement::FindDragged(Editor, Payload); Entry != nullptr && !Editor.IsViewingGame())
    {
        const FAssetEntry Dropped = *Entry;
        FAssetPlacement::Place(Editor, Dropped, Data.View.UnprojectToGround(Mouse * Data.Density, Data.PictureSize));
    }
}

TArray<FMenuItem> FViewport::BuildContextMenu(const FViewportData& Data, MEditor& Editor)
{
    // Where, and what is selected
    TArray<FMenuItem> Items;
    const MEntity Selected = Editor.GetSelection();
    const FVector Point = Data.ContextPoint;
    const FString At = FString::Format("[{:.0f}, {:.0f}, {:.0f}]", Point.X, Point.Y, Point.Z);
    const int32 SelectedCount = Editor.GetSelectedEntities().Num();
    const FString What = SelectedCount > 1 ? FString::Format("{} selected", SelectedCount) : (Selected.IsValid() ? FString(Selected.GetName()) : FString("nothing selected"));
    Items.Add(FMenus::Header(FString::Format("At {:.0f}, {:.0f} \xC2\xB7 {}", Point.X, Point.Y, What)));

    // Placing at the spot
    Items.Add(FMenus::SubmenuBegin("Place Here", !Editor.IsPlaying()));
    const FString Empty[] = {FString::Format("entity.create --location={}", At)};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Empty Entity", Empty));
    const FString Sprite[] = {FString::Format("entity.create --name=Sprite --location={}", At), FString("component.add --component=Sprite")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Sprite", Sprite));
    const FString Camera[] = {FString::Format("entity.create --name=Camera --location={}", At), FString("component.add --component=Camera")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Camera", Camera));
    Items.Add(FMenus::SubmenuBegin("Light"));
    const FString Sun[] = {FString::Format("entity.create --name=Sun --location={}", At), FString("component.add --component=DirectionalLight"),
        FString("property.set --path=Transform.Local.Rotation --value=[0, 0.4226, 0, 0.9063]")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Directional Light", Sun));
    const FString Sky[] = {FString::Format("entity.create --name=Sky --location={}", At), FString("component.add --component=SkyLight")};
    Items.Add(FMenus::Lines(Editor, "entity.create", "Sky Light", Sky));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::SubmenuBegin("Prefab"));
    FMenus::AddPrefabs(Items, Editor, FString::Format("--location={}", At));
    Items.Add(FMenus::SubmenuEnd());
    Items.Add(FMenus::SubmenuEnd());

    // The selection's transform
    Items.Add(FMenus::Separator());
    if (const FTransformComponent* const Transform = Selected.IsValid() ? Selected.Find<FTransformComponent>() : nullptr)
    {
        const FString Reference = FWorldCommands::GetReference(Selected);
        const FVector Location = Transform->Local.Location;
        const auto Snap = [](float Value)
        {
            return FMath::Round(Value / SnapLocation) * SnapLocation;
        };
        const FString Align[] = {FString::Format("property.set --entity={} --path=Transform.Local.Location --value=[{}, {}, {}]", Reference, Snap(Location.X), Snap(Location.Y), Snap(Location.Z))};
        FMenuItem AlignItem = FMenus::Lines(Editor, "property.set", "Align to Grid", Align);
        AlignItem.Tooltip = FString::Format("Moves it to the nearest point of the {:.0f} cm grid", SnapLocation);
        Items.Add(MoveTemp(AlignItem));
        Items.Add(FMenus::Command(Editor, "property.reset", MCommandArguments().Set("entity", Reference).Set("path", "Transform.Local.Rotation"), "Reset Rotation"));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Align to Grid", "Select an entity with a transform first"));
        Items.Add(FMenus::Unavailable("Reset Rotation", "Select an entity with a transform first"));
    }
    Items.Add(FMenus::Unavailable("Snap to Floor", "Needs 3D collision, which is not built yet", "End"));

    // Folders and prefabs
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::SubmenuBegin("Group into Folder", Selected.IsValid() && !Editor.IsPlaying()));
    Items.Add(FMenus::Note("Folder name"));
    Items.Add(FMenus::Field("Enemies", Data.GroupFolder, static_cast<int32>(EViewportAction::TypeGroupFolder)));
    Items.Add(FMenus::Action("Group", static_cast<int32>(EViewportAction::GroupIntoFolder), false, !Data.GroupFolder.IsEmpty()));
    Items.Add(FMenus::SubmenuEnd());
    if (Selected.IsValid() && MPrefabLibrary::IsSavedAsObject(Selected))
    {
        Items.Add(FMenus::Command(Editor, "prefab.create", MCommandArguments().Set("entity", FWorldCommands::GetReference(Selected)), "Make Prefab from Selection"));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Make Prefab from Selection", Selected.IsValid() ? "The selection is part of a prefab instance already: unpack it first" : "Select an entity first"));
    }

    // The view
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Command(Editor, "view.focus"));
    if (Selected.IsValid() && Selected.Has<FCameraComponent>() && Selected.Has<FTransformComponent>())
    {
        Items.Add(FMenus::Command(Editor, "view.pilot", MCommandArguments().Set("entity", FWorldCommands::GetReference(Selected)), FString::Format("Pilot '{}'", Selected.GetName())));
    }
    else
    {
        Items.Add(FMenus::Unavailable("Pilot Camera", "Select a camera entity first"));
    }
    Items.Add(FMenus::SubmenuBegin("Bookmark This View", !Editor.GetScene().IsUntitled()));
    for (int32 Slot = 1; Slot <= FViewBookmarks::SlotCount; ++Slot)
    {
        Items.Add(FMenus::Command(Editor, FString::Format("view.bookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
    }
    Items.Add(FMenus::SubmenuEnd());
    const TArray<int32> Slots = FViewBookmarks::GetSlots(Data.BookmarkSetting.Get(), Editor.GetScene().GetReference());
    Items.Add(FMenus::SubmenuBegin("Go to Bookmark", !Slots.IsEmpty()));
    for (const int32 Slot : Slots)
    {
        Items.Add(FMenus::Command(Editor, FString::Format("view.goToBookmark{}", Slot), {}, FString::Format("Bookmark {}", Slot)));
    }
    Items.Add(FMenus::SubmenuEnd());
    return Items;
}

TArray<FMenuItem> FViewport::BuildViewMenu(const FViewportData& Data)
{
    TArray<FMenuItem> Items;
    for (const EEditorView Choice : ViewportViews)
    {
        const FString Name = Choice == EEditorView::Perspective ? FString("Perspective") : FString::Format("{} (orthographic)", MEditorViewCamera::GetName(Choice));
        FMenuItem Item = FMenus::Action(Name, static_cast<int32>(EViewportAction::SetView), Data.View.View == Choice, true, FString::Format("{}", static_cast<int32>(Choice)));
        Item.Shortcut = FString(MEditorViewCamera::GetShortcut(Choice));
        Items.Add(MoveTemp(Item));
    }
    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Action("2D Plane", static_cast<int32>(EViewportAction::SetPlaneView), false, true));
    return Items;
}

FMenus::FRunResult FViewport::RunMenuItem(FViewportData& Data, MEditor& Editor, const FMenuItem& Item, const FMenuChoice& Choice)
{
    if (Item.Kind != EMenuItemKind::Action && Item.Kind != EMenuItemKind::Field)
    {
        return FMenus::Run(Editor, Item);
    }
    switch (static_cast<EViewportAction>(Item.Action))
    {
    case EViewportAction::SetLayout:
        SetLayout(Data, Editor, Item.Value == "4" ? EViewportLayout::Four : (Item.Value == "2" ? EViewportLayout::Two : EViewportLayout::One));
        break;
    case EViewportAction::ToggleShow:
        for (int32 Index = 0; Index < 5; ++Index)
        {
            if (Item.Value == ShowNames[Index])
            {
                FViewportSteps::GetShown(Data, Index) = !FViewportSteps::GetShown(Data, Index);
            }
        }
        FViewportSteps::SaveShown(Data, Editor);
        break;
    case EViewportAction::ToggleDebug:
        if (MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>())
        {
            Debug->SetShown(Item.Value, !Debug->IsShown(Item.Value));
            Editor.GetApplication().SetUserSetting("debug.Show", Debug->GetShownList());
        }
        break;
    case EViewportAction::SetView:
        for (const EEditorView View : ViewportViews)
        {
            if (Item.Value == FString::Format("{}", static_cast<int32>(View)))
            {
                SetView(Data, View);
            }
        }
        break;
    case EViewportAction::SetPlaneView:
        SetPlaneView(Data, Editor);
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

TArray<FSpriteQuad> FViewport::GatherSprites(FViewportData& Data, MEditor& Editor, const TFunction<const MTexture*(FAssetId)>& Find)
{
    TArray<FSpriteQuad> Quads = GatherWorldSprites(Data, Editor, Editor.GetShownWorld(), true, Find);
    Data.DrawnSprites = Quads.Num();
    return Quads;
}

TArray<FSpriteQuad> FViewport::GatherDropPreview(FViewportData& Data, MEditor& Editor, const TFunction<const MTexture*(FAssetId)>& Find)
{
    if (!Data.DropPreview.IsValid() || Data.DropPreviewPane != Data.CurrentPane)
    {
        return {};
    }
    TArray<FSpriteQuad> Quads = GatherWorldSprites(Data, Editor, *Data.DropPreview, false, Find);
    for (FSpriteQuad& Quad : Quads)
    {
        Quad.Tint.A = static_cast<uint8>(Quad.Tint.A * 3 / 5);
    }
    return Quads;
}

void FViewport::UpdateDropPreview(FViewportData& Data, MEditor& Editor, FStringView Payload, FVector2 Mouse)
{
    // Built once per dragged asset, then moved under the mouse on the plane
    const FAssetEntry* const Entry = FAssetPlacement::FindDragged(Editor, Payload);
    if (Entry == nullptr)
    {
        EndDropPreview(Data);
        return;
    }
    if (!Data.DropPreview.IsValid() || Data.DropPreviewAsset != Entry->Id)
    {
        Data.DropPreview = MWorld::Create();
        Data.DropPreviewAsset = Entry->Id;
        Data.DropPreviewRoot = FAssetPlacement::BuildPreview(Editor, *Entry, *Data.DropPreview);
    }
    Data.DropPreviewPane = Data.CurrentPane;
    if (FTransformComponent* const Transform = Data.DropPreviewRoot.IsValid() ? Data.DropPreviewRoot.FindToEdit<FTransformComponent>() : nullptr)
    {
        Transform->Local.Location = Data.View.UnprojectToGround(Mouse * Data.Density, Data.PictureSize);
        Data.DropPreview->RefreshTransforms();
    }
}

void FViewport::EndDropPreview(FViewportData& Data)
{
    Data.DropPreview.Reset();
    Data.DropPreviewAsset = FAssetId();
    Data.DropPreviewRoot = MEntity();
    Data.DropPreviewPane = IndexNone;
}

TArray<FSpriteQuad> FViewport::GatherWorldSprites(FViewportData& Data, MEditor& Editor, MWorld& World, bool bEditWorld, const TFunction<const MTexture*(FAssetId)>& Find)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    // Each sprite lies on its plane: the texture's width along the entity's forward axis, as the world renderer draws it
    TArray<FSpriteQuad> Quads;
    World.Each<FSpriteComponent, FTransformComponent>(
        [&](MEntity Entity, const FSpriteComponent& Sprite, const FTransformComponent& Transform)
        {
            if (!Sprite.bVisible || (bEditWorld && !Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity)))
            {
                return;
            }
            const FVector2 Center = Plane.ToPlane(Transform.World.Location);
            const float Angle = Plane.ToPlaneAngle(Transform.World.Rotation);
            const FVector2 U = FVector2::FromAngle(Angle) * (Sprite.Size.X * Transform.World.Scale.X * 0.5f);
            const FVector2 V = FVector2::FromAngle(Angle - FMath::Pi * 0.5f) * (Sprite.Size.Y * Transform.World.Scale.Y * 0.5f);
            const FVector2 PlaneCorners[] = {Center - U - V, Center + U - V, Center + U + V, Center - U + V};
            // In the edit world, a flipbook plays on the drawn sprite only; the world keeps its authored frame
            FAssetId Texture = Sprite.Texture;
            FVector2 RegionPosition = Sprite.RegionPosition;
            FVector2 RegionSize = Sprite.RegionSize;
            if (const FFlipbookComponent* const Player = Editor.IsPlaying() ? nullptr : Entity.Find<FFlipbookComponent>(); Player != nullptr && Player->Flipbook.IsValid())
            {
                if (const FFlipbook* const Flipbook = Editor.GetApplication().GetAssets().FindFlipbook(Player->Flipbook))
                {
                    const float Seconds = Player->Time + (Player->bPlaying ? static_cast<float>(Editor.GetApplication().GetRunSeconds()) * Player->Speed : 0.0f);
                    Texture = Flipbook->Texture;
                    RegionPosition = FFlipbooks::GetFramePosition(*Flipbook, FFlipbooks::GetFrameAt(*Flipbook, Seconds));
                    RegionSize = Flipbook->FrameSize;
                }
            }
            FSpriteQuad Quad{.Entity = Entity, .Texture = Texture.IsValid() ? Find(Texture) : nullptr, .Tint = Sprite.Tint, .DrawOrder = Sprite.DrawOrder};
            if (Quad.Texture != nullptr && RegionSize.X > 0.0f && RegionSize.Y > 0.0f)
            {
                // A region shows part of the texture, as a flipbook frame does
                const FVector2 Whole = Quad.Texture->GetSize();
                Quad.TexelMin = {RegionPosition.X / Whole.X, RegionPosition.Y / Whole.Y};
                Quad.TexelMax = {(RegionPosition.X + RegionSize.X) / Whole.X, (RegionPosition.Y + RegionSize.Y) / Whole.Y};
            }
            if (!Entity.IsActive())
            {
                // An entity that is off shows faintly in the editor, so it can still be found
                Quad.Tint.A = static_cast<uint8>(Quad.Tint.A / 4);
            }
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const FCameraPoint Point = Data.View.Project(Plane.FromPlane(PlaneCorners[Index], Plane.GetDepth(Transform.World.Location)), Data.PictureSize);
                Quad.Corners[Index] = Point.Screen;
                Quad.bBehind = Quad.bBehind || Point.Depth <= 1.0f;
                Quad.Depth += Point.Depth * 0.25f;
            }
            Quads.Add(Quad);
        });

    // Seen from above or below, the draw order decides; from the side, the farthest goes first
    const bool bFromAbove = Data.View.View == EEditorView::Top || Data.View.View == EEditorView::Bottom;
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

TArray<FGridLine> FViewport::GetGridLines(const FViewportData& Data, FColor LineColor)
{
    TArray<FGridLine> Lines;
    const MEditorViewCamera& View = Data.View;
    const FVector2 PictureSize{FMath::Floor(Data.PictureSize.X), FMath::Floor(Data.PictureSize.Y)};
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
            return FViewportGizmo::GetAxisColor(Index).WithAlpha(150);
        };
        for (float Value = FMath::Floor((CenterRight - HalfWidth) / Spacing) * Spacing; Value <= CenterRight + HalfWidth; Value += Spacing)
        {
            const float X = PictureSize.X * 0.5f + (Value - CenterRight) * View.PixelsPerCentimeter;
            Lines.Add({.From = {X, 0.0f}, .To = {X, PictureSize.Y}, .Color = FMath::Abs(Value) < 0.5f ? AxisColor(Up) : LineColor});
        }
        for (float Value = FMath::Floor((CenterUp - HalfHeight) / Spacing) * Spacing; Value <= CenterUp + HalfHeight; Value += Spacing)
        {
            const float Y = PictureSize.Y * 0.5f - (Value - CenterUp) * View.PixelsPerCentimeter;
            Lines.Add({.From = {0.0f, Y}, .To = {PictureSize.X, Y}, .Color = FMath::Abs(Value) < 0.5f ? AxisColor(Right) : LineColor});
        }
        return Lines;
    }

    // The ground around the target, in perspective: lines a meter apart, or ten or a hundred from farther away, the axes in their colors
    const float Spacing = View.Distance < 3000.0f ? 100.0f : (View.Distance < 30000.0f ? 1000.0f : 10000.0f);
    const float Extent = Spacing * 30.0f;
    const float BaseX = FMath::Round(View.Target.X / Spacing) * Spacing;
    const float BaseY = FMath::Round(View.Target.Y / Spacing) * Spacing;
    const FCameraView Camera = View.GetCameraView();
    for (float Offset = -Extent; Offset <= Extent; Offset += Spacing)
    {
        FVector2 From;
        FVector2 To;
        if (FViewportScene::ProjectLine(Camera, PictureSize, {BaseX - Extent, BaseY + Offset, 0.0f}, {BaseX + Extent, BaseY + Offset, 0.0f}, From, To))
        {
            Lines.Add({.From = From, .To = To, .Color = FMath::Abs(BaseY + Offset) < 0.5f ? FViewportGizmo::GetAxisColor(0).WithAlpha(150) : LineColor});
        }
        if (FViewportScene::ProjectLine(Camera, PictureSize, {BaseX + Offset, BaseY - Extent, 0.0f}, {BaseX + Offset, BaseY + Extent, 0.0f}, From, To))
        {
            Lines.Add({.From = From, .To = To, .Color = FMath::Abs(BaseX + Offset) < 0.5f ? FViewportGizmo::GetAxisColor(1).WithAlpha(150) : LineColor});
        }
    }
    return Lines;
}

FColor FViewport::GetBackground(MEditor& Editor, FColor Base)
{
    const MEntity SceneSettings = FScene::FindSettings(Editor.GetShownWorld());
    return SceneSettings.IsValid() ? SceneSettings.Get<FSceneSettingsComponent>().Background : Base;
}

bool FViewport::GetPlaySelection(const FViewportData& Data, MEditor& Editor, FVector2& OutPlace, float& OutRadius)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    const MEntity Selected = Editor.GetSelection();
    if (!Selected.IsValid() || !Selected.Has<FTransformComponent>() || !Data.PlayView.IsSet() || !Data.PlayView.GetValue().bOrthographic)
    {
        return false;
    }
    OutPlace = Plane.ToPlane(Selected.Get<FTransformComponent>().World.Location);
    OutRadius = 9.0f / Data.PlayView.GetValue().PixelsPerCentimeter;
    return true;
}

FViewportOverlayView FViewport::GetOverlay(const FViewportData& Data, MEditor& Editor, FColor Accent, FColor Faint)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    FViewportOverlayView Overlay;
    MWorld& World = Editor.GetShownWorld();

    // The colliders whose debug drawing is on, as the game would show them
    if (const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>())
    {
        TArray<FDebugShape> Shapes;
        FPhysics2DDebug::AddColliderShapes(*Debug, World, 1.0f, Shapes);
        FPhysics3DDebug::AddColliderShapes(*Debug, World, 1.0f, Shapes);
        for (const FDebugShape& Shape : Debug->GetShapes())
        {
            Shapes.Add(Shape);
        }
        for (const FDebugShape& Shape : Shapes)
        {
            if (Shape.Kind == EDebugShape::Text)
            {
                // Words just right of their point, as the overlay writes from the top-left
                const FCameraPoint At = FViewportSteps::ToCanvas(Data, Shape.From);
                if (At.Depth > 0.0f)
                {
                    Overlay.Texts.Add({.Position = At.Screen, .Text = Shape.Text, .Color = Shape.Color});
                }
                continue;
            }
            FViewportSteps::AddShape(Overlay.Lines, Data, Plane, Shape);
        }
    }

    // A prefab's origin: where an instance's place is, which the prefab's root sits on
    if (Data.bShowPivot && !Editor.IsPlaying() && Editor.GetScene().IsPrefab())
    {
        const FVector2 Origin = FViewportSteps::ToCanvas(Data, FVector{}).Screen;
        Overlay.Markers.Add({.Position = Origin, .Color = Accent});
        Overlay.Texts.Add({.Position = Origin + FVector2{9.0f * Data.Density, 2.0f * Data.Density}, .Text = "pivot", .Color = Faint});
    }

    // Camera frames, dashed, with the camera's name and the size it shows
    if (Data.bShowCameraFrames)
    {
        World.Each<FCameraComponent, FTransformComponent>(
            [&](MEntity Entity, const FCameraComponent& Camera, const FTransformComponent& Transform)
            {
                // A camera with perspective shows its frustum when selected instead
                if (Camera.Projection == ECameraProjection::Perspective)
                {
                    return;
                }
                const float HalfHeight = Camera.ViewSize * 0.5f;
                const float HalfWidth = HalfHeight * 16.0f / 9.0f;
                const FVector2 Center = Plane.ToPlane(Transform.World.Location);
                FVector2 Corners[4];
                const FVector2 Offsets[] = {{-HalfWidth, HalfHeight}, {HalfWidth, HalfHeight}, {HalfWidth, -HalfHeight}, {-HalfWidth, -HalfHeight}};
                for (int32 Index = 0; Index < 4; ++Index)
                {
                    Corners[Index] = FViewportSteps::ToCanvas(Data, Plane.FromPlane(Center + Offsets[Index], 0.0f)).Screen;
                }
                const FColor Color = Editor.IsSelected(Entity) ? Accent : Faint.WithAlpha(150);
                for (int32 Index = 0; Index < 4; ++Index)
                {
                    Overlay.Lines.Add({.From = Corners[Index], .To = Corners[(Index + 1) % 4], .Color = Color, .Width = 1.0f, .bDashed = true});
                }
                Overlay.Texts.Add({.Position = Corners[0], .Text = FString::Format("{} \xC2\xB7 {:.0f} \xC3\x97 {:.0f}", Entity.GetName(), HalfWidth * 2.0f, HalfHeight * 2.0f), .Color = Color});
            });
    }

    // A marker on every entity, the selected ones larger, with their bounds: a light shows as a badge, and a camera as a
    // camera in the orthographic views and a badge in perspective, where an entity with a mesh shows only the mesh
    const bool bPerspective = !Data.View.IsOrthographic();
    if (Data.bShowIcons || Data.bShowBounds)
    {
        World.Each<FTransformComponent>(
            [&](MEntity Entity, const FTransformComponent& Transform)
            {
                const bool bSelected = Editor.IsSelected(Entity);
                const FCameraPoint Point = FViewportSteps::ToCanvas(Data, Transform.World.Location);
                if (Point.Depth <= 0.0f || Editor.IsHiddenInEditor(Entity))
                {
                    return;
                }
                if (Data.bShowIcons)
                {
                    FOverlayMarker Marker{.Position = Point.Screen, .bSelected = bSelected, .Color = bSelected ? Accent : Faint};
                    if (Entity.Has<FDirectionalLightComponent>() || Entity.Has<FSkyLightComponent>())
                    {
                        Marker.Icon = EMarkerIcon::Badge;
                        Marker.Picture = Entity.Has<FDirectionalLightComponent>() ? EBadgePicture::Sun : EBadgePicture::Sky;
                    }
                    else if (Entity.Has<FCameraComponent>())
                    {
                        Marker.Icon = bPerspective ? EMarkerIcon::Badge : EMarkerIcon::Camera;
                        Marker.Picture = EBadgePicture::Camera;
                    }
                    if (Marker.Icon != EMarkerIcon::Dot || !bPerspective || !Entity.Has<FStaticMeshComponent>())
                    {
                        Overlay.Markers.Add(Marker);
                    }
                }
                const FSpriteComponent* const Sprite = Entity.Find<FSpriteComponent>();
                if (Data.bShowBounds && bSelected && Sprite != nullptr)
                {
                    const FVector2 Center = Plane.ToPlane(Transform.World.Location);
                    const float Angle = Plane.ToPlaneAngle(Transform.World.Rotation);
                    const FVector2 U = FVector2::FromAngle(Angle) * (Sprite->Size.X * Transform.World.Scale.X * 0.5f);
                    const FVector2 V = FVector2::FromAngle(Angle - FMath::Pi * 0.5f) * (Sprite->Size.Y * Transform.World.Scale.Y * 0.5f);
                    const FVector2 Corners[] = {Center - U - V, Center + U - V, Center + U + V, Center - U + V};
                    for (int32 Index = 0; Index < 4; ++Index)
                    {
                        const FVector2 From = FViewportSteps::ToCanvas(Data, Plane.FromPlane(Corners[Index], Plane.GetDepth(Transform.World.Location))).Screen;
                        const FVector2 To = FViewportSteps::ToCanvas(Data, Plane.FromPlane(Corners[(Index + 1) % 4], Plane.GetDepth(Transform.World.Location))).Screen;
                        Overlay.Lines.Add({.From = From, .To = To, .Color = Accent, .Width = 1.5f});
                    }
                }
            });
    }

    // What the selection shows in 3D: a camera's frustum, a sun's direction, a mesh's box
    FViewportScene::AddSelectionLines(Overlay.Lines, Data, Editor, Accent);

    // The gizmo of the tool on the selection: arrows, rings, or boxes, with the handle under the mouse or dragged lit
    const MEntity Selection = Editor.GetSelection();
    const FTransformComponent* const Transform = Selection.IsValid() ? Selection.Find<FTransformComponent>() : nullptr;
    if (Transform != nullptr && Data.Tool != EViewportTool::Select)
    {
        const FCameraView Camera = Data.View.GetCameraView();
        const FGizmoFrame Frame = FViewportGizmo::MakeFrame(Camera, Data.PictureSize, Transform->World, Data.Space, Data.Tool, HandleLength * Data.Density);
        Overlay.Gizmo.bVisible = true;
        Overlay.Gizmo.Tool = Data.Tool;
        Overlay.Gizmo.Shapes = FViewportGizmo::BuildShapes(Frame, Data.Tool, Camera, Data.PictureSize, Data.Density, Data.Dragging != EGizmoPart::None ? Data.Dragging : Data.Hovered);
    }
    return Overlay;
}

FPlayOverlayView FViewport::GetPlayOverlay(const FViewportData& Data, MEditor& Editor)
{
    MApplication& Application = Editor.GetApplication();
    const float FrameRate = Application.GetFrameRate();
    FPlayOverlayView View;
    View.Banner = FString(Editor.IsEjected() ? (Editor.IsPaused() ? FStringView("Ejected and paused \xC2\xB7 F8 gives the game its view and controls") : FStringView("Ejected \xC2\xB7 the game runs without its controls \xC2\xB7 F8 gives them back"))
                          : (Editor.IsPaused() ? FStringView("Paused \xC2\xB7 step one frame at a time") : (Editor.IsSimulatingPrefab() ? FStringView("Simulating the prefab \xC2\xB7 changes are discarded on Stop") : FStringView("Playing in editor \xC2\xB7 changes are discarded on Stop"))));
    View.Stats = {
        FString::Format("fps       {}", Editor.IsPaused() || FrameRate <= 0.0f ? FString("\xE2\x80\x94") : FString::Format("{:.0f}", FrameRate)),
        FString::Format("fixed     {:.0f} Hz", 1.0f / Application.GetFixedDeltaTime()),
        FString::Format("speed     {}\xC3\x97", Application.GetTimeScale()),
        FString::Format("frame     {}", Application.GetFrameCount()),
        FString::Format("entities  {}", Editor.GetShownWorld().GetEntityCount()),
        FString::Format("sprites   {}", Data.DrawnSprites),
    };
    return View;
}

TArray<FNavigationBall> FViewport::GetNavigation(const FViewportData& Data)
{
    struct FBall
    {
        FVector Axis;
        int32 Color;
        bool bPositive;
        EEditorView View;
        FStringView Label;
    };
    static constexpr FBall Balls[] = {
        {{1.0f, 0.0f, 0.0f}, 0, true, EEditorView::Back, "X"},
        {{0.0f, 1.0f, 0.0f}, 1, true, EEditorView::Right, "Y"},
        {{0.0f, 0.0f, 1.0f}, 2, true, EEditorView::Top, "Z"},
        {{-1.0f, 0.0f, 0.0f}, 0, false, EEditorView::Front, ""},
        {{0.0f, -1.0f, 0.0f}, 1, false, EEditorView::Left, ""},
        {{0.0f, 0.0f, -1.0f}, 2, false, EEditorView::Bottom, ""},
    };
    const FVector Right = Data.View.GetRight();
    const FVector Up = Data.View.GetUp();
    const FVector Forward = Data.View.GetForward();
    TArray<const FBall*> Order;
    for (const FBall& Ball : Balls)
    {
        Order.Add(&Ball);
    }

    // The far balls first, so the near ones cover them
    Order.Sort([&Forward](const FBall* Left, const FBall* RightBall) { return FVector::DotProduct(Left->Axis, Forward) > FVector::DotProduct(RightBall->Axis, Forward); });
    TArray<FNavigationBall> Result;
    for (const FBall* Ball : Order)
    {
        Result.Add({.Offset = FVector2{FVector::DotProduct(Ball->Axis, Right), -FVector::DotProduct(Ball->Axis, Up)}, .Color = Ball->Color, .bPositive = Ball->bPositive, .Label = FString(Ball->Label), .View = Ball->View});
    }
    return Result;
}

FString FViewport::GetViewLabel(const FViewportData& Data)
{
    return FString::Format("{}{}  {}", MEditorViewCamera::GetName(Data.View.View), Data.View.IsOrthographic() ? " \xC2\xB7 Ortho" : "", SUI::IconText(EUIIcon::ChevronDown));
}

FString FViewport::GetMoveHint(const FViewportData& Data)
{
    if (Data.View.IsOrthographic())
    {
        return FString("drag: pan \xC2\xB7 wheel: zoom");
    }
    if (Data.bFlying)
    {
        return FString::Format("WASD QE: fly \xC2\xB7 {:.1f} m/s \xC2\xB7 wheel: speed", Data.View.FlySpeed / 100.0f);
    }
    return FString("right drag + WASD: fly \xC2\xB7 Alt drag: orbit \xC2\xB7 wheel: zoom");
}
