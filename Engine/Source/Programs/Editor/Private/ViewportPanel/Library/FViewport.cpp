#include "ViewportPanel/Library/FViewport.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommandArguments.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "Profiling/MTraceScope.h"
#include "Rendering/Library/FRenderFrames.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewportCommands.h"
#include "ViewportPanel/Library/FViewportDrawing.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "World/FScenePlane.h"

// The snaps' flags: location, rotation, scale
static constexpr bool FViewportData::* SnapFlags[] = {
    &FViewportData::bSnapLocation, &FViewportData::bSnapRotation, &FViewportData::bSnapScale};

// The settings the viewport keeps between runs
static constexpr FStringView ViewportSettings[] = {
    "editor.ViewportShown", "editor.ViewportPanes", "editor.FlySpeed"};

void FViewport::Start(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    // The shown things, the layout, the bookmarks and the fly speed last between runs
    MSettings& Settings = Editor.GetApplication().GetSubsystem<MSettings>();
    FViewportMenus::LoadShown(Data, Editor);
    Data.bKeepBookmarks = !Settings.GetFile(ESettingLayer::User).IsEmpty();
    if (Data.bKeepBookmarks)
    {
        if (const TResult<FViewBookmarkList> Bookmarks = FViewBookmarks::Load(Editor.GetProjectName()); Bookmarks.IsOk())
        {
            Data.Bookmarks = Bookmarks.GetValue();
        }
        else
        {
            // A file that cannot be read is left as it is, so saving a bookmark never wipes the others
            Data.bKeepBookmarks = false;
            SUI::Notify(EUINotify::Warning,
                FString::Format("The view bookmarks cannot be read, and new ones last only until the editor closes: {}",
                    Bookmarks.GetError().Message));
        }
    }
    FSettingDesc PaneCount;
    PaneCount.Name = "editor.ViewportPanes";
    PaneCount.Description = "How many panes the viewport shows: 1, 2 or 4";
    PaneCount.Section = "Editor";
    PaneCount.bPreference = true;
    const TSetting<int32> PaneSetting = Settings.Register<int32>(MoveTemp(PaneCount), 1);
    Data.Layout = GetLayout(PaneSetting.Get());
    while (Data.Panes.Num() < GetPaneCount(Data))
    {
        static constexpr EEditorView FirstViews[] = {EEditorView::Top, EEditorView::Front, EEditorView::Right, EEditorView::Perspective};
        FEditorViewPose Pose;
        Pose.View = GetPaneCount(Data) == 2 && Data.Panes.Num() == 1 ? EEditorView::Front : FirstViews[Data.Panes.Num()];
        FViewportPane Pane;
        Pane.View.MoveTo(Pose);
        Data.Panes.Add(Pane);
    }
    FSettingDesc FlySpeed;
    FlySpeed.Name = "editor.FlySpeed";
    FlySpeed.Description = "How fast the editor's perspective view flies, in centimeters per second";
    FlySpeed.Section = "Editor";
    FlySpeed.bPreference = true;
    const TSetting<float> FlySpeedSetting = Settings.Register<float>(MoveTemp(FlySpeed), FViewportData().FlySpeed);
    Data.FlySpeed = FViewportNavigation::ClampFlySpeed(FlySpeedSetting.Get());

    FViewportCommands::Register(Tool, Data, Editor);
}

void FViewport::Stop(MEditor& Editor)
{
    for (const FStringView Name : ViewportSettings)
    {
        Editor.GetApplication().GetSubsystem<MSettings>().Unregister(Name);
    }
}

FVector FViewport::GetViewCenter(const FViewportData& Data)
{
    return FVector(Data.GetPane().View.GetPose().Target.X, Data.GetPane().View.GetPose().Target.Y, 0.0f);
}

void FViewport::BeginFrame(FViewportData& Data, MEditor& Editor, FVector2 Size, float Density)
{
    const FScenePlane Plane = FScenePlane::Of(Editor.GetShownWorld());
    FViewportPane& Pane = Data.GetPane();
    Pane.PictureSize = Size * Density;
    Data.Density = Density;
    FViewportMenus::ReadShown(Data);
    // Ejecting keeps what the game's camera showed, so the free view starts there; Simulate keeps the editor's view
    Data.bPlayCameraShown = Data.bPlayCameraShown && Editor.IsPlaying();
    if (Editor.IsEjected() != Data.bWasEjected)
    {
        Data.bWasEjected = Editor.IsEjected();
        if (Data.bWasEjected && Data.bPlayCameraShown && Pane.View.GetPose().IsOrthographic() && Data.PlayView.IsSet()
            && Data.PlayView.GetValue().bOrthographic)
        {
            FEditorViewPose Pose = Pane.View.GetPose();
            Pose.Target = Plane.FromPlane(Data.PlayView.GetValue().GetPlaneCenter(), Plane.GetDepth(Pose.Target));
            Pose.PixelsPerCentimeter = Data.PlayView.GetValue().PixelsPerCentimeter * Data.Density;
            Pane.View.MoveTo(Pose);
        }
    }
    // A smooth move goes on. In the pane the commands act on, a document the view has not seen yet gets its first look,
    // and what waited for the picture's size runs
    Pane.View.Advance(FViewportNavigation::GetFrameSeconds(Editor));
    if (Data.CurrentPane == Data.ActivePane && Pane.PictureSize.X >= 1.0f && Pane.PictureSize.Y >= 1.0f)
    {
        FViewportNavigation::TakeView(Data, Editor);
        FViewportNavigation::RunWaitingLook(Data);
    }
}

bool FViewport::HandleInput(FViewportData& Data, MEditor& Editor, const FViewportInput& Input, bool bOverNavigation)
{
    FViewportPane& Pane = Data.GetPane();
    const bool bPlaying = Editor.IsPlaying();
    const bool bViewingGame = Editor.IsViewingGame();
    const FVector2 Mouse = Input.Mouse * Data.Density;

    // The gizmo takes the mouse first, then the view's navigation, which waits while the game's camera shows the world
    const bool bGizmo = FViewportEdits::UpdateDrag(Data, Editor, Input);
    if (bViewingGame)
    {
        FViewportNavigation::StopNavigating(Data, Editor);
        Data.bFlew = false;
    }
    else
    {
        FViewportNavigation::Navigate(Data, Editor, Editor.GetShownWorld(), Input);
    }

    // A click picks the entity alone; with Ctrl, it joins or leaves the selection. Alt and a click orbit or pan instead
    const bool bOrbitClick = Input.bAlt && !bViewingGame;
    if (Input.bClicked && !bGizmo && !bOverNavigation && !bOrbitClick)
    {
        if (bViewingGame)
        {
            Editor.Select(PickInPlay(Data, Editor, Mouse));
        }
        else if (const MEntity Hit = Pick(Data, Editor, Mouse, nullptr, true); Input.bCtrl)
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
        // One trace for both the menu's spot and the pick
        const FMeshHit Under = FViewportScene::PickMesh(Data, Editor, Mouse, true);
        Data.ContextPoint = Under.Entity.IsValid() ? Under.Location : Pane.View.UnprojectToGround(Mouse, Pane.PictureSize);
        const MEntity Hit = Pick(Data, Editor, Mouse, &Under, true);
        Data.bContextOnEntity = Hit.IsValid();
        if (Hit.IsValid() && !Editor.IsSelected(Hit))
        {
            Editor.Select(Hit);
        }
        return true;
    }
    return false;
}

void FViewport::UpdateHover(FViewportData& Data, MEditor& Editor, const FViewportInput& Input, bool bOverPicture)
{
    // Nothing is hovered while the view moves, the gizmo has the mouse, or Alt makes a click orbit
    FViewportPane& Pane = Data.GetPane();
    const bool bMoving = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle || Data.bFlying;
    const bool bOrbitClick = Input.bAlt && !Pane.View.GetPose().IsOrthographic();
    if (!bOverPicture || bMoving || bOrbitClick || Editor.IsPlaying() || Data.Drag.Part != EGizmoPart::None
        || Data.Hovered != EGizmoPart::None)
    {
        Pane.HoveredEntity = MEntity();
        Pane.HoverPixel.Reset();
        return;
    }

    // Picking traces meshes, so it runs again only when the mouse, the world, the selection or the document changed
    const FVector2 Mouse = Input.Mouse * Data.Density;
    const uint64 World = Editor.GetShownWorld().GetSerial();
    const uint64 Changes = Editor.GetTransactions().GetChangeCount();
    if (Pane.HoverPixel.IsSet() && Pane.HoverPixel.GetValue() == Mouse && Pane.HoverWorld == World
        && Pane.HoverSelection == Editor.GetSelectionSerial() && Pane.HoverChanges == Changes)
    {
        return;
    }
    Pane.HoverPixel = Mouse;
    Pane.HoverWorld = World;
    Pane.HoverSelection = Editor.GetSelectionSerial();
    Pane.HoverChanges = Changes;

    // Meshes not yet read from disk are hit by their boxes until their triangles arrive
    ENGINE_TRACE_SCOPE("Editor.Hover");
    const MEntity Hit = MEditor::GetSelectable(Pick(Data, Editor, Mouse, nullptr, false));
    Pane.HoveredEntity = Hit.IsValid() && !Editor.IsSelected(Hit) ? Hit : MEntity();
}

FSceneStripView FViewport::GetSceneStrip(const FViewportData& Data, MEditor& Editor)
{
    FSceneStripView Strip;
    Strip.bCanOpenOther = !Editor.IsPlaying();
    if (const MEntity Piloted =
            Data.Piloted.IsValid() && !Editor.IsPlaying() ? Editor.GetShownWorld().FindById(Data.Piloted) : MEntity();
        Piloted.IsValid())
    {
        Strip.Piloted = FString(Piloted.GetName());
        Strip.PilotedIcon = FEntityIcons::GetIcon(Piloted);
        Strip.PilotedColor = FEntityIcons::GetColor(Piloted);
    }
    if (const MSceneDocument& Active = Editor.GetActiveFile(); Active.IsPrefab() && (!Editor.IsPlaying() || Editor.IsSimulatingPrefab()))
    {
        Strip.Prefab.bShown = true;
        Strip.Prefab.bCollision = FViewportMenus::IsCollisionShown(Editor.GetDebugDraw());
        Strip.Prefab.bPivot = Data.bShowPivot;
        Strip.Prefab.bSimulating = Editor.IsSimulatingPrefab();
    }
    const TArray<MEditorDocument*> Documents = Editor.GetDocuments();
    for (int32 Index = 0; Index < Documents.Num(); ++Index)
    {
        MSceneDocument& File = Documents[Index]->GetFile();
        const bool bPrefab = File.IsPrefab();
        const FAssetEntry* const Asset = Editor.FindDocumentAsset(File);
        FDocumentTabView Tab;
        Tab.Name = File.GetName();
        Tab.bActive = Index == Editor.GetActiveDocument();
        Tab.bUnsaved = File.GetUnsavedCount() > 0;
        Tab.bCanClose = bPrefab && !Editor.IsPlaying();
        if (bPrefab)
        {
            Tab.Tooltip = Asset != nullptr ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().Describe(*Asset) : File.GetName();
        }
        else
        {
            Tab.Tooltip = Editor.IsPlaying() ? "The scene being played" : "The open scene; + opens another one";
        }
        Strip.Tabs.Add(MoveTemp(Tab));
    }
    return Strip;
}

int32 FViewport::GetPaneCount(const FViewportData& Data)
{
    return Data.Layout == EViewportLayout::Four ? 4 : (Data.Layout == EViewportLayout::Two ? 2 : 1);
}

EViewportLayout FViewport::GetLayout(int64 Panes)
{
    return Panes >= 4 ? EViewportLayout::Four : (Panes == 2 ? EViewportLayout::Two : EViewportLayout::One);
}

void FViewport::ActivatePane(FViewportData& Data, int32 Index)
{
    if (Index != Data.ActivePane)
    {
        FViewportNavigation::ReleaseDisc(Data);
    }
    Data.ActivePane = Index;
}

EViewportLayout FViewport::ReadLayout(FStringView Panes)
{
    return GetLayout(FString(Panes).ToInt64().Get(1));
}

void FViewport::SetLayout(FViewportData& Data, MEditor& Editor, EViewportLayout Layout)
{
    // Every pane's camera is kept, then the new panes look at what the first one does, through the view's own lens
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
    Data.ActivePane = FMath::Min(Data.ActivePane, Count - 1);
    SelectPane(Data, Data.ActivePane);
    Editor.GetApplication().SetUserSetting("editor.ViewportPanes", FString::Format("{}", Count));
}

void FViewport::NoteGameFrame(FViewportData& Data, const FRenderFrame& Frame, FVector2 PictureSize)
{
    Data.DrawnSprites = Frame.Sprites.Num();
    Data.PlayView = FRenderFrames::GetCameraView(Frame, PictureSize / Data.Density);
    Data.bPlayCameraShown = true;
}

void FViewport::SelectPane(FViewportData& Data, int32 Index)
{
    if (Data.Panes.IsValidIndex(Index))
    {
        Data.CurrentPane = Index;
    }
}

FViewportViews FViewport::WriteViews(const FViewportData& Data)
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

void FViewport::ReadViews(FViewportData& Data, MEditor& Editor, const FViewportViews& Views)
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
    Data.CurrentPane = FMath::Clamp(Views.ActivePane, 0, GetPaneCount(Data) - 1);
    Data.ActivePane = Data.CurrentPane;

    // The opened documents' first look at them would otherwise replace these views
    Data.SeenOpenCount = Editor.GetDocumentSerial();
    Data.WaitingLook.Reset();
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

bool FViewport::IsSnapping(const FViewportData& Data, int32 Snap)
{
    return Data.*SnapFlags[FMath::Clamp(Snap, 0, 2)];
}

void FViewport::ToggleSnap(FViewportData& Data, int32 Snap)
{
    bool& bSnap = Data.*SnapFlags[FMath::Clamp(Snap, 0, 2)];
    bSnap = !bSnap;
}

FString FViewport::DescribeDrop(MEditor& Editor, FStringView Payload)
{
    // The editor's view takes what can be placed; the game's camera does not
    const FAssetEntry* const Entry = FAssetPlacement::FindDragged(Editor, Payload);
    if (Entry == nullptr || Editor.IsViewingGame() || !FAssetPlacement::CanPlace(Editor, *Entry))
    {
        return FString();
    }
    return FString::Format("Place {}", MAssetRegistry::GetDisplayName(*Entry));
}

void FViewport::Drop(FViewportData& Data, MEditor& Editor, FStringView Payload, FVector2 Mouse)
{
    // On the mesh under the mouse, else on the ground, else on the plane
    if (const FAssetEntry* const Entry = FAssetPlacement::FindDragged(Editor, Payload); Entry != nullptr && !Editor.IsViewingGame())
    {
        const FAssetEntry Dropped = *Entry;
        FAssetPlacement::Place(Editor, Dropped, FViewportScene::FindPlacePoint(Data, Editor, Editor.GetShownWorld(), Mouse * Data.Density));
    }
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
        Data.LastPreviewPixel.Reset();
    }
    // Finding the surface under the mouse tests triangles, so only when the mouse, the view or the pane changed
    const FVector2 Pixel = Mouse * Data.Density;
    if (!Data.LastPreviewPixel.IsSet() || Data.LastPreviewPixel.GetValue() != Pixel
        || Data.LastPreviewPose != Data.GetPane().View.GetPose() || Data.DropPreviewPane != Data.CurrentPane)
    {
        Data.LastPreviewPixel = Pixel;
        Data.LastPreviewPose = Data.GetPane().View.GetPose();
        Data.DropPreviewPane = Data.CurrentPane;
        Data.PreviewPoint = FViewportScene::FindPlacePoint(Data, Editor, Editor.GetShownWorld(), Pixel);
    }

    // Rested as the drop rests it, again each frame so a mesh that loads during the drag lifts
    FTransformComponent* const Transform =
        Data.DropPreviewRoot.IsValid() ? Data.DropPreviewRoot.FindComponentToEdit<FTransformComponent>() : nullptr;
    const FVector Resting = FAssetPlacement::GetRestingPoint(Editor, *Entry, Data.PreviewPoint);
    if (Transform != nullptr && Transform->Local.Location != Resting)
    {
        Transform->Local.Location = Resting;
        Data.DropPreview->RefreshTransforms();
    }
}

void FViewport::EndDropPreview(FViewportData& Data)
{
    Data.DropPreview.Reset();
    Data.DropPreviewAsset = FAssetId();
    Data.DropPreviewRoot = MEntity();
    Data.DropPreviewPane = IndexNone;
    Data.LastPreviewPixel.Reset();
}

MEntity FViewport::Pick(FViewportData& Data, MEditor& Editor, FVector2 Screen, const FMeshHit* Traced, bool bWait)
{
    FViewportPane& Pane = Data.GetPane();
    if (!Pane.View.GetPose().IsOrthographic() && Data.bShowIcons)
    {
        if (const MEntity Badge = FViewportScene::PickBadge(Data, Editor, Screen); Badge.IsValid())
        {
            return Badge;
        }
    }
    const TArray<FSpriteQuad> Quads = FViewportDrawing::GatherSprites(Data, Editor, {});
    for (int32 Index = Quads.Num() - 1; Index >= 0; --Index)
    {
        const FSpriteQuad& Quad = Quads[Index];
        if (Quad.bBehind)
        {
            continue;
        }
        if (FViewportGizmo::IsInside(Quad.Corners, Screen))
        {
            return Quad.Entity;
        }
    }
    if (const FMeshHit Hit = Traced != nullptr ? *Traced : FViewportScene::PickMesh(Data, Editor, Screen, bWait); Hit.Entity.IsValid())
    {
        return Hit.Entity;
    }
    const float Reach = 9.0f * Data.Density;
    MEntity Best;
    float BestDistance = Reach;
    const auto Consider = [&Editor, &Pane, Screen, &Best, &BestDistance](MEntity Entity, const FTransformComponent& Transform)
    {
        if (Editor.IsHiddenInEditor(Entity))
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
    Editor.GetShownWorld().Each<FTransformComponent>(Consider);
    return Best;
}

MEntity FViewport::PickInPlay(const FViewportData& Data, MEditor& Editor, FVector2 Mouse)
{
    MEntity Best;
    if (!Data.PlayView.IsSet())
    {
        return Best;
    }
    const FCameraView& View = Data.PlayView.GetValue();
    const FVector2 Size = Data.GetPane().PictureSize / Data.Density;
    const FVector2 Point = Mouse / Data.Density;
    float BestDistance = 0.0f;
    const auto Consider = [&View, Size, Point, &Best, &BestDistance](MEntity Entity, const FTransformComponent& Transform)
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
        if (const FSpriteComponent* const Sprite = Entity.FindComponent<FSpriteComponent>())
        {
            Radius = FMath::Max(Radius, FMath::Max(Sprite->Size.X, Sprite->Size.Y) * 0.5f * Scale);
        }
        if (Distance <= Radius && (!Best.IsValid() || Distance < BestDistance))
        {
            Best = Entity;
            BestDistance = Distance;
        }
    };
    Editor.GetShownWorld().Each<FTransformComponent>(Consider);
    return Best;
}
