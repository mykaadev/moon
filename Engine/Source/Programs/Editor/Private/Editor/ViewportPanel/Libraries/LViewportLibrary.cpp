#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/Common/Libraries/LEntityIconsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "Editor/ViewportPanel/Libraries/LViewBookmarksLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportCommandsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportDrawingLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportEditsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"
#include "EditorFramework/Documents/Objects/MEditorDocument.h"
#include "EditorFramework/EditorSettings/Types/FEditorSettings.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Sprites/Subsystems/SSpriteSheetsSubsystem.h"
#include "World/Types/FScenePlane.h"

void LViewportLibrary::Start(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    // The shown things, the layout, the bookmarks and the fly speed last between runs
    const MSettingRegistry& Settings = Editor.GetApplication().GetSubsystem<MSettingRegistry>();
    LViewportMenusLibrary::ReadShown(Data, Editor);
    Data.bKeepBookmarks = !Settings.GetFile(ESettingLayer::User).IsEmpty();
    if (Data.bKeepBookmarks)
    {
        if (const TResult<FViewBookmarkList> Bookmarks = LViewBookmarksLibrary::Load(Editor.GetProjectName()); Bookmarks.IsOk())
        {
            Data.Bookmarks = Bookmarks.GetValue();
        }
        else
        {
            // A file that cannot be read is left as it is, so saving a bookmark never wipes the others
            Data.bKeepBookmarks = false;
            LUILibrary::Notify(EUINotify::Warning,
                FString::Format("The view bookmarks cannot be read, and new ones last only until the editor closes: {}",
                    Bookmarks.GetError().Message));
        }
    }
    Data.Layout = GetLayout(Settings.GetSettings<FEditorSettings>().ViewportPanes);
    while (Data.Panes.Num() < GetPaneCount(Data))
    {
        static constexpr EEditorView FirstViews[] = {EEditorView::Top, EEditorView::Front, EEditorView::Right, EEditorView::Perspective};
        FEditorViewPose Pose;
        Pose.View = GetPaneCount(Data) == 2 && Data.Panes.Num() == 1 ? EEditorView::Front : FirstViews[Data.Panes.Num()];
        FViewportPane Pane;
        Pane.View.MoveTo(Pose);
        Data.Panes.Add(Pane);
    }
    Data.FlySpeed = LViewportNavigationLibrary::ReadSavedFlySpeed(Editor);

    LViewportSnapsLibrary::RegisterSettings(Data, Editor);
    LViewportCommandsLibrary::Register(Tool, Data, Editor);
}

void LViewportLibrary::Stop(MEditor& Editor)
{
    LViewportSnapsLibrary::UnregisterSettings(Editor);
}

FVector LViewportLibrary::GetViewCenter(const FViewportData& Data)
{
    return Data.GetPane().View.GetPose().Target;
}

void LViewportLibrary::BeginFrame(FViewportData& Data, MEditor& Editor, FVector2 Size, float Density)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    FViewportPane& Pane = Data.GetPane();
    Pane.PictureSize = Size * Density;
    Data.Density = Density;
    LViewportMenusLibrary::ReadShown(Data, Editor);
    // Ejecting keeps what the game's camera showed; Simulate keeps the editor's view
    Data.bPlayCameraShown = Data.bPlayCameraShown && Editor.IsPlaying();
    if (Editor.GetPlay().IsEjected() != Data.bWasEjected)
    {
        Data.bWasEjected = Editor.GetPlay().IsEjected();
        if (Data.bWasEjected && Data.bPlayCameraShown && Pane.View.GetPose().IsOrthographic() && Data.PlayView.IsSet()
            && Data.PlayView.GetValue().bOrthographic)
        {
            FEditorViewPose Pose = Pane.View.GetPose();
            Pose.Target = Plane.FromPlane(Data.PlayView.GetValue().GetPlaneCenter(), Plane.GetDepth(Pose.Target));
            Pose.PixelsPerCentimeter = Data.PlayView.GetValue().PixelsPerCentimeter * Data.Density;
            Pane.View.MoveTo(Pose);
        }
    }
    // A smooth move goes on; in the active pane, a new document gets its first look
    Pane.View.Advance(LViewportNavigationLibrary::GetFrameSeconds(Editor));
    if (Data.CurrentPane == Data.ActivePane && Pane.PictureSize.X >= 1.0f && Pane.PictureSize.Y >= 1.0f)
    {
        LViewportNavigationLibrary::TakeView(Data, Editor);
        LViewportNavigationLibrary::RunWaitingLook(Data);
    }
}

bool LViewportLibrary::HandleInput(FViewportData& Data, MEditor& Editor, const FViewportInput& Input, bool bOverNavigation)
{
    FViewportPane& Pane = Data.GetPane();
    const bool bPlaying = Editor.IsPlaying();
    const bool bViewingGame = Editor.GetPlay().IsViewingGame();
    const FVector2 Mouse = Input.Mouse * Data.Density;

    // The gizmo takes the mouse first, then the view's navigation
    const bool bGizmo = LViewportEditsLibrary::UpdateDrag(Data, Editor, Input);
    if (bViewingGame)
    {
        LViewportNavigationLibrary::StopNavigating(Data, Editor);
        Data.bFlew = false;
    }
    else
    {
        LViewportNavigationLibrary::Navigate(Data, Editor, Editor.GetShownWorld(), Input);
    }

    // A click picks the entity alone; with Ctrl, it joins or leaves the selection. A running game has its clicks to itself
    const bool bOrbitClick = Input.bAlt && !bViewingGame;
    if (Input.bClicked && !IsMouseForGame(Editor) && !bGizmo && !bOverNavigation && !bOrbitClick)
    {
        if (bViewingGame)
        {
            Editor.Select(PickInPlay(Data, Editor, Mouse));
        }
        else if (const FEntity Hit = Pick(Data, Editor, Mouse, nullptr, true); Input.bCtrl)
        {
            Editor.GetSelected().Toggle(Hit);
        }
        else
        {
            Editor.Select(Hit);
        }
    }

    // A right click without a drag opens the menu of what is under the mouse
    if (!bPlaying && Input.bRightClicked && !bOverNavigation && !Data.bFlew)
    {
        // One trace for both the menu's spot and the pick
        const FMeshHit Under = LViewportSceneLibrary::PickMesh(Data, Editor, Mouse, true);
        Data.ContextPoint = Under.Entity.IsValid() ? Under.Location : Pane.View.UnprojectToGround(Mouse, Pane.PictureSize);
        const FEntity Hit = Pick(Data, Editor, Mouse, &Under, true);
        Data.bContextOnEntity = Hit.IsValid();
        if (Hit.IsValid() && !Editor.IsSelected(Hit))
        {
            Editor.Select(Hit);
        }
        return true;
    }
    return false;
}

void LViewportLibrary::UpdateHover(FViewportData& Data, MEditor& Editor, const FViewportInput& Input, bool bOverPicture)
{
    // Nothing is hovered while the view moves, the gizmo has the mouse, or Alt makes a click orbit
    FViewportPane& Pane = Data.GetPane();
    const bool bMoving = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle || Data.bFlying;
    const bool bOrbitClick = Input.bAlt && !Pane.View.GetPose().IsOrthographic();
    if (!bOverPicture || bMoving || bOrbitClick || Editor.IsPlaying() || Data.Drag.Part != EGizmoPart::None
        || Data.Hovered != EGizmoPart::None)
    {
        Pane.HoveredEntity = FEntity();
        Pane.HoverPixel.Reset();
        return;
    }

    // Picking traces meshes, so it runs again only when its inputs changed
    const FVector2 Mouse = Input.Mouse * Data.Density;
    const uint64 World = Editor.GetShownWorld().GetSerial();
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    if (Pane.HoverPixel.IsSet() && Pane.HoverPixel.GetValue() == Mouse && Pane.HoverWorld == World
        && Pane.HoverSelection == Editor.GetSelected().GetSerial() && Pane.HoverChanges == Changes)
    {
        return;
    }
    Pane.HoverPixel = Mouse;
    Pane.HoverWorld = World;
    Pane.HoverSelection = Editor.GetSelected().GetSerial();
    Pane.HoverChanges = Changes;

    // Meshes not yet read from disk are hit by their boxes until their triangles arrive
    ENGINE_TRACE_SCOPE("Editor.Hover");
    const FEntity Hit = MEditorSelection::GetSelectable(Pick(Data, Editor, Mouse, nullptr, false));
    Pane.HoveredEntity = Hit.IsValid() && !Editor.IsSelected(Hit) ? Hit : FEntity();
}

FSceneStripView LViewportLibrary::GetSceneStrip(const FViewportData& Data, MEditor& Editor)
{
    FSceneStripView Strip;
    if (const FEntity Piloted =
            Data.Piloted.IsValid() && !Editor.IsPlaying() ? Editor.GetShownWorld().FindById(Data.Piloted) : FEntity();
        Piloted.IsValid())
    {
        Strip.Piloted = FString(Piloted.GetName());
        Strip.PilotedIcon = LEntityIconsLibrary::GetIcon(Editor, Piloted);
        Strip.PilotedColor = LEntityIconsLibrary::GetColor(Editor, Piloted);
    }
    if (const MSceneDocument& Active = Editor.GetActiveFile(); Active.IsPrefab() && (!Editor.IsPlaying() || Editor.GetPlay().IsSimulatingPrefab()))
    {
        Strip.Prefab.bShown = true;
        Strip.Prefab.bCollision = LViewportMenusLibrary::IsCollisionShown(Editor.GetDebugDraw());
        Strip.Prefab.bPivot = Data.bShowPivot;
        Strip.Prefab.bSimulating = Editor.GetPlay().IsSimulatingPrefab();
    }
    return Strip;
}

int32 LViewportLibrary::GetPaneCount(const FViewportData& Data)
{
    return Data.Layout == EViewportLayout::Four ? 4 : (Data.Layout == EViewportLayout::Two ? 2 : 1);
}

EViewportLayout LViewportLibrary::GetLayout(int64 Panes)
{
    return Panes >= 4 ? EViewportLayout::Four : (Panes == 2 ? EViewportLayout::Two : EViewportLayout::One);
}

void LViewportLibrary::ActivatePane(FViewportData& Data, int32 Index)
{
    if (Index != Data.ActivePane)
    {
        LViewportNavigationLibrary::ReleaseDisc(Data);
    }
    Data.ActivePane = Index;
}

EViewportLayout LViewportLibrary::ReadLayout(FStringView Panes)
{
    return GetLayout(FString(Panes).ToInt64().Get(1));
}

void LViewportLibrary::SetLayout(FViewportData& Data, MEditor& Editor, EViewportLayout Layout)
{
    // Every pane's camera is kept, then the new panes look at what the first one does
    Data.Layout = Layout;
    const int32 Count = GetPaneCount(Data);
    static constexpr EEditorView NewViews[] = {EEditorView::Top, EEditorView::Front, EEditorView::Right, EEditorView::Perspective};
    while (Data.Panes.Num() < Count)
    {
        FViewportPane Pane;
        Pane.View = Data.Panes[0].View;
        FEditorViewPose Pose = Data.Panes[0].View.GetPose();
        Pose.View = Count == 2 ? EEditorView::Front : NewViews[Data.Panes.Num()];
        Pose.bPlane = false;
        Pane.View.MoveTo(Pose);
        Pane.View.SetFieldOfView(MEditorViewCamera::DefaultFieldOfView);
        Data.Panes.Add(Pane);
    }
    Data.ActivePane = LMathLibrary::Min(Data.ActivePane, Count - 1);
    SelectPane(Data, Data.ActivePane);
    Editor.GetApplication().SetUserSetting("editor.ViewportPanes", FString::Format("{}", Count));
}

void LViewportLibrary::NoteGameFrame(FViewportData& Data, const FRenderFrame& Frame, FVector2 PictureSize)
{
    Data.DrawnSprites = Frame.Sprites.Num();
    Data.PlayView = LRenderFramesLibrary::GetCameraView(Frame, PictureSize / Data.Density);
    Data.bPlayCameraShown = true;
}

void LViewportLibrary::SelectPane(FViewportData& Data, int32 Index)
{
    if (Data.Panes.IsValidIndex(Index))
    {
        Data.CurrentPane = Index;
    }
}

FViewportViews LViewportLibrary::WriteViews(const FViewportData& Data)
{
    FViewportViews Views;
    Views.Layout = Data.Layout;
    Views.ActivePane = Data.ActivePane;
    for (int32 Index = 0; Index < GetPaneCount(Data) && Index < Data.Panes.Num(); ++Index)
    {
        Views.Poses.Add(Data.Panes[Index].View.GetFinalPose());
    }
    return Views;
}

void LViewportLibrary::ReadViews(FViewportData& Data, MEditor& Editor, const FViewportViews& Views)
{
    if (Views.Poses.IsEmpty())
    {
        return;
    }
    SetLayout(Data, Editor, Views.Layout);
    for (int32 Index = 0; Index < Views.Poses.Num() && Index < Data.Panes.Num(); ++Index)
    {
        if (Views.Poses[Index].PixelsPerCentimeter > 0.0f)
        {
            Data.Panes[Index].View.MoveTo(Views.Poses[Index]);
        }
    }
    Data.CurrentPane = LMathLibrary::Clamp(Views.ActivePane, 0, GetPaneCount(Data) - 1);
    Data.ActivePane = Data.CurrentPane;

    // The opened documents' first look at them would otherwise replace these views
    Data.SeenOpenCount = Editor.GetDocumentSerial();
    Data.WaitingLook.Reset();
}

void LViewportLibrary::ActivateDocument(MEditor& Editor, int32 Index)
{
    if (!Editor.IsPlaying())
    {
        Editor.ActivateDocument(Index);
    }
}

void LViewportLibrary::OpenOtherScene(MEditor& Editor)
{
    Editor.GetTool<MSceneDialogsTool>().ShowOpen();
}

FString LViewportLibrary::DescribeDrop(MEditor& Editor, FStringView Payload)
{
    // The editor's view takes what can be placed; the game's camera does not
    const FAssetEntry* const Entry = LAssetPlacementLibrary::FindDragged(Editor, Payload);
    if (Entry == nullptr || Editor.GetPlay().IsViewingGame() || !LAssetPlacementLibrary::CanPlace(Editor, *Entry))
    {
        return FString();
    }
    return FString::Format("Place {}", MAssetRegistry::GetDisplayName(*Entry));
}

void LViewportLibrary::Drop(FViewportData& Data, MEditor& Editor, FStringView Payload, FVector2 Mouse)
{
    // On the mesh under the mouse, else on the ground, else on the plane
    if (const FAssetEntry* const Entry = LAssetPlacementLibrary::FindDragged(Editor, Payload); Entry != nullptr && !Editor.GetPlay().IsViewingGame())
    {
        const FAssetEntry Dropped = *Entry;
        LAssetPlacementLibrary::Place(Editor, Dropped, LViewportSceneLibrary::FindPlacePoint(Data, Editor, Editor.GetShownWorld(), Mouse * Data.Density));
    }
}

void LViewportLibrary::UpdateDropPreview(FViewportData& Data, MEditor& Editor, FStringView Payload, FVector2 Mouse)
{
    // Built once per dragged asset, then moved under the mouse on the plane
    const FAssetEntry* const Entry = LAssetPlacementLibrary::FindDragged(Editor, Payload);
    if (Entry == nullptr)
    {
        EndDropPreview(Data);
        return;
    }
    if (!Data.DropPreview.IsValid() || Data.DropPreviewAsset != Entry->Id)
    {
        Data.DropPreview = MWorld::Create();
        Data.DropPreviewAsset = Entry->Id;
        Data.DropPreviewRoot = LAssetPlacementLibrary::BuildPreview(Editor, *Entry, *Data.DropPreview);
        Data.LastPreviewPixel.Reset();
    }
    // Finding the surface under the mouse tests triangles, so only when inputs changed
    const FVector2 Pixel = Mouse * Data.Density;
    if (!Data.LastPreviewPixel.IsSet() || Data.LastPreviewPixel.GetValue() != Pixel
        || Data.LastPreviewPose != Data.GetPane().View.GetPose() || Data.DropPreviewPane != Data.CurrentPane)
    {
        Data.LastPreviewPixel = Pixel;
        Data.LastPreviewPose = Data.GetPane().View.GetPose();
        Data.DropPreviewPane = Data.CurrentPane;
        Data.PreviewPoint = LViewportSceneLibrary::FindPlacePoint(Data, Editor, Editor.GetShownWorld(), Pixel);
    }

    // Rested as the drop rests it, again each frame so a mesh that loads during the drag lifts
    CTransformComponent* const Transform =
        Data.DropPreviewRoot.IsValid() ? Data.DropPreviewRoot.FindComponentToEdit<CTransformComponent>() : nullptr;
    const FVector Resting = LAssetPlacementLibrary::GetRestingPoint(Editor, *Entry, Data.PreviewPoint);
    if (Transform != nullptr && Transform->Local.Location != Resting)
    {
        Transform->Local.Location = Resting;
        Data.DropPreview->RefreshTransforms();
    }
}

void LViewportLibrary::EndDropPreview(FViewportData& Data)
{
    Data.DropPreview.Reset();
    Data.DropPreviewAsset = FAssetId();
    Data.DropPreviewRoot = FEntity();
    Data.DropPreviewPane = IndexNone;
    Data.LastPreviewPixel.Reset();
}

FEntity LViewportLibrary::Pick(FViewportData& Data, MEditor& Editor, FVector2 Screen, const FMeshHit* Traced, bool bWait)
{
    FViewportPane& Pane = Data.GetPane();
    if (Data.bShowIcons)
    {
        // A badge comes before all that is around it: in a 2D scene there is nearly always a sprite behind it
        if (const FEntity Badge = LViewportSceneLibrary::PickBadge(Data, Editor, Screen); Badge.IsValid())
        {
            return Badge;
        }
    }
    const FRenderFlatWater* const Water = LViewportSceneLibrary::FindWater(Data, Editor, Screen);
    const TArray<FSpriteQuad> Quads = LViewportDrawingLibrary::GatherSprites(Data, Editor, {});
    for (int32 Index = Quads.Num() - 1; Index >= 0; --Index)
    {
        const FSpriteQuad& Quad = Quads[Index];
        if (Water != nullptr && Quad.Order.DrawOrder <= Water->DrawOrder)
        {
            break;
        }
        if (Quad.bBehind || Editor.GetMarks().IsLocked(Quad.Entity))
        {
            continue;
        }
        if (LViewportGizmoLibrary::IsInside(Quad.Corners, Screen))
        {
            return Quad.Entity;
        }
    }
    if (Water != nullptr)
    {
        return Water->Entity;
    }
    if (const FMeshHit Hit = Traced != nullptr ? *Traced : LViewportSceneLibrary::PickMesh(Data, Editor, Screen, bWait); Hit.Entity.IsValid())
    {
        return Hit.Entity;
    }
    const float Reach = 9.0f * Data.Density;
    FEntity Best;
    float BestDistance = Reach;
    const auto Consider = [&Editor, &Pane, Screen, &Best, &BestDistance](FEntity Entity, const CTransformComponent& Transform)
    {
        if (Editor.GetMarks().IsHidden(Entity) || Editor.GetMarks().IsLocked(Entity))
        {
            return;
        }
        const FCameraPoint Point = Pane.View.Project(Transform.World.Location, Pane.PictureSize);
        const float Distance = (Point.Screen - Screen).Length();
        if (Point.Depth > 0.0f && Distance <= BestDistance)
        {
            Best = Entity;
            BestDistance = Distance;
        }
    };
    Editor.GetShownWorld().Each<CTransformComponent>(Consider);
    return Best;
}

bool LViewportLibrary::IsMouseForGame(MEditor& Editor)
{
    return Editor.GetPlay().IsViewingGame() && !Editor.GetPlay().IsPaused() && !Editor.GetApplication().GetSubsystem<SInputSubsystem>().IsMouseFreed();
}

FEntity LViewportLibrary::PickInPlay(const FViewportData& Data, MEditor& Editor, FVector2 Mouse)
{
    FEntity Best;
    if (!Data.PlayView.IsSet())
    {
        return Best;
    }
    const FCameraView& View = Data.PlayView.GetValue();
    const FVector2 Size = Data.GetPane().PictureSize / Data.Density;
    const FVector2 Point = Mouse / Data.Density;
    float BestDistance = 0.0f;
    const auto Consider = [&Editor, &View, Size, Point, &Best, &BestDistance](FEntity Entity, const CTransformComponent& Transform)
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
        if (const CSpriteComponent* const Sprite = Entity.FindComponent<CSpriteComponent>())
        {
            const FVector2 Shown = Editor.GetApplication().GetSubsystem<SSpriteSheetsSubsystem>().FindShape(*Sprite, FVector::One()).Size;
            Radius = LMathLibrary::Max(Radius, LMathLibrary::Max(LMathLibrary::Abs(Shown.X), LMathLibrary::Abs(Shown.Y)) * 0.5f * Scale);
        }
        if (Distance <= Radius && (!Best.IsValid() || Distance < BestDistance))
        {
            Best = Entity;
            BestDistance = Distance;
        }
    };
    Editor.GetShownWorld().Each<CTransformComponent>(Consider);
    return Best;
}
