#pragma once

#include "Common/Library/Menus.h"
#include "CoreMinimal.h"
#include "ViewportPanel/Data/ViewportData.h"

// The Viewport panel (Scene.Viewport), as the Main board draws it: a strip with the open
// scene and the kind of its view; a bar with the tools (Select, Move, Rotate, Scale), the
// snaps (16 cm, 15 degrees, 0.25), the view modes and the Show menu; then the scene, seen
// from one of seven views (Perspective, Top, Bottom, Front, Back, Right, Left), with a grid,
// the sprites, a marker for every entity, camera frames and the gizmo of the tool. The
// navigation gizmo and the view menu sit at the bottom left. While the game plays, it shows
// the game through its own camera, with a banner and the play stats. It draws and renders;
// the FViewport library decides what is drawn and does what the mouse asks, over FViewportData
//
// Owner of:   the picture it draws into and the world renderer; the viewport's state (through the library only)
// Writes:     Start, Stop, Render, SetTool, SetView
// Reads:      GetViewCenter
// Events:     none
// Uses:       the editor, the FViewport library, the renderer, the UI layer
// Saved:      nothing itself; the library keeps the shown things
class SViewportPanel final
{
public: // Functions
    /** The viewport of InEditor */
    explicit SViewportPanel(class MEditor& InEditor);

    /** Releases the picture and the world renderer */
    ~SViewportPanel();

    SViewportPanel(const SViewportPanel&) = delete;
    SViewportPanel& operator=(const SViewportPanel&) = delete;

    /** Registers the panel, its commands and its setting */
    void Start();

    /** Removes them */
    void Stop();

    /** Draws the shown world into the picture. The editor calls it once per frame, after the panels were laid out */
    void Render(class MRenderer& Renderer);

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] FVector GetViewCenter() const;

    /** Chooses the tool, or the view */
    void SetTool(EViewportTool Tool);
    void SetView(EEditorView View);

private:
    /** Draws the panel: the scene strip, the tool bar, the picture with its overlays, and the mouse's work */
    void Draw();

    /** Draws the strip with the open scene */
    void DrawSceneStrip();

    /** Draws the bar of tools, snaps, view modes and the Show menu */
    void DrawToolBar();

    /** Draws what lies over the picture while editing. Size is the picture's size in UI pixels */
    void DrawOverlays(const class SUICanvas& Canvas, FVector2 Size);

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

    /** Finds the sprites' textures, and draws the game while it plays */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The picture the world is drawn into */
    TUniquePtr<class MTexture> Picture;

    /** True when the panel was drawn in this frame, so the picture is seen */
    bool bDrawn = false;
};
