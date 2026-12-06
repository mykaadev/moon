#pragma once

#include "Common/Library/FMenus.h"
#include "CoreMinimal.h"
#include "Rendering/Library/FRenderViews.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "ViewportPanel/Library/FViewport.h"

// The Viewport panel (Scene.Viewport), as the Main board draws it: a strip with the open
// scene and the kind of its view; a bar with the tools (Select, Move, Rotate, Scale), the
// snaps (16 cm, 15 degrees, 0.25), the view modes and the Show menu; then the scene, seen
// from one of seven views (Perspective, Top, Bottom, Front, Back, Right, Left), with a grid,
// the sprites, badges on lights and cameras, camera frames and the gizmo of the tool. The
// navigation gizmo and the view menu sit at the bottom left. While the game plays, it shows
// the game through its own camera, with a banner and the play stats. It draws and renders;
// the FViewport library decides what is drawn and does what the mouse asks, over FViewportData.
// It splits into two or four panes, each with a camera of its own
class SViewportPanel final
{
public: // Functions
    /** The viewport of InEditor */
    explicit SViewportPanel(class MEditor& InEditor);

    /** Releases the pictures, the badges and the world renderer */
    ~SViewportPanel();

    SViewportPanel(const SViewportPanel&) = delete;
    SViewportPanel& operator=(const SViewportPanel&) = delete;

    /** Registers the panel, its commands and its setting */
    void Start();

    /** Removes them, and releases the pictures, the badges and the world renderer while the renderer still runs */
    void Stop();

    /** Draws the shown world into the picture. The editor calls it once per frame, after the panels were laid out */
    void Render(class MRenderer& Renderer);

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] FVector GetViewCenter() const;

    /** The panes and their cameras as text, to restore after a restart */
    [[nodiscard]] FString WriteViews() { return FViewport::WriteViews(Data); }

    /** Takes back the panes and cameras that WriteViews wrote */
    void ReadViews(FStringView Text) { FViewport::ReadViews(Data, Editor, Text); }

    /** Chooses the tool, or the view */
    void SetTool(EViewportTool Tool);
    void SetView(EEditorView View);

private:
    /** Draws the panel: the scene strip, the tool bar, then each pane */
    void Draw();

    /** Draws pane Index at Size: its picture with its overlays, and the mouse's work when it is the active pane. True when it asks for the right-click menu */
    [[nodiscard]] bool DrawPane(int32 Index, FVector2 Size, bool bSplit);

    /** Draws the shown world into Picture, as the current pane sees it, making the picture when its size changed; Frozen is the pane's frozen culling */
    void RenderPane(class MRenderer& Renderer, TUniquePtr<class MTexture>& Picture, TOptional<FFrozenCulling>& Frozen);

    /** Draws the strip with a tab for each open document */
    void DrawSceneStrip();

    /** Draws the strip under the tabs while a prefab's tab is active: its path and id, Browse, and what the view shows */
    void DrawPrefabStrip(const struct FPrefabStripView& Prefab);

    /** Draws the bar of tools, snaps, view modes and the Show menu */
    void DrawToolBar();

    /** Makes the current pane's overlay for this frame, and draws its words and the gizmo over the picture */
    void DrawOverlays(const class SUICanvas& Canvas);

    /** Draws the current pane's overlay lines and the frame's marks into the scene started in what is drawn into; while the game shows through its camera, the selection's ring instead */
    void DrawSceneOverlay(class MRenderer& Renderer);

    /** Starts the current pane's scene in the view Mode and draws its meshes, with the drop preview's, and its debug drawing; Frozen is the pane's frozen culling */
    void RenderScene(class MRenderer& Renderer, ESceneViewMode Mode, TOptional<FFrozenCulling>& Frozen);

    /** Makes WorldRenderer's meshes follow the editor's rules with bEdit, what it hides left out and what is off darkened, else the game's; a change sends every mesh again */
    void UseMeshRules(bool bEdit);

    /** Draws the banner, the frame and the stats while the game plays */
    void DrawPlayOverlay(const class SUICanvas& Canvas, FVector2 Size);

    /** Draws the navigation gizmo and the view menu at the bottom left; true when the mouse is on them */
    [[nodiscard]] bool DrawNavigation(const class SUICanvas& Canvas, FVector2 Size);

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The viewport's state, which only the FViewport library reads and writes */
    FViewportData Data;

    /** Draws the shown world, as the game draws itself while it plays, else as the editor sees it; finds the sprites' textures */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The rules WorldRenderer's meshes last followed: 0 for the game's, else a number for what the editor hid and whether it played */
    uint64 MeshRules = ~0ull;

    /** The picture of each pane, which the world is drawn into */
    TArray<TUniquePtr<class MTexture>> Pictures;

    /** The panes drawn in this frame, whose pictures are seen */
    TArray<int32> DrawnPanes;

    /** The view each pane's camera culls by while culling is frozen, or unset */
    TArray<TOptional<FFrozenCulling>> FrozenCulling;

    /** The marks every pane draws in this frame, made once for all of them */
    FViewportOverlayView Marks;

    /** What each pane draws over its picture in this frame, by pane */
    TArray<FViewportOverlayView> Overlays;

    /** Each badge picture's texture, by picture, and their size in pixels; 0 before they are made */
    TUniquePtr<class MTexture> BadgeTextures[static_cast<int32>(EBadgePicture::Count)];
    int32 BadgeTextureSize = 0;
};
