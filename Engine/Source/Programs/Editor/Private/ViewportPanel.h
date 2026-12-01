#pragma once

#include "CoreMinimal.h"
#include "EditorView.h"
#include "Math/Transform.h"
#include "Rendering/Camera2D.h"
#include "Settings/Settings.h"
#include "World/World.h"

// What a drag in the viewport does to the selection
enum class EViewportTool : uint8
{
    Select,
    Move,
    Rotate,
    Scale,
};

// How the viewport draws the scene
enum class EViewMode : uint8
{
    Lit,        // final colors
    Unlit,      // base colors
    Wireframe,  // edges only
    Lighting,   // light without color
    Complexity, // cost per pixel
};

// The Viewport panel (Scene.Viewport), as the Main board draws it: a strip with the open
// scene and the kind of its view; a bar with the tools (Select, Move, Rotate, Scale), the
// snaps (16 cm, 15 degrees, 0.25), the view modes and the Show menu; then the scene, seen
// from one of seven views (Perspective, Top, Bottom, Front, Back, Right, Left), with a grid,
// the sprites, a marker for every entity, camera frames and the gizmo of the tool. The
// navigation gizmo and the view menu sit at the bottom left. While the game plays, it shows
// the game through its own camera, with a banner and the play stats
//
// Owner of:   the picture it draws into, the view camera, the tool, the snaps, the view mode, the shown things, the drag in progress
// Writes:     Start, Stop, Render, SetTool, SetView
// Reads:      GetViewCenter
// Events:     none
// Uses:       the editor, the renderer, the asset manager, the UI layer
// Saved:      the shown things, in editor.ViewportShow of the user's settings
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

    /** Chooses the tool */
    void SetTool(EViewportTool InTool) { Tool = InTool; }

    /** Looks from View */
    void SetView(EEditorView View);

private: // Types
    /** A part of the gizmo */
    enum class EGizmoPart : uint8
    {
        None,
        AxisX,
        AxisY,
        AxisZ,
        Ring,
        Center,
    };

    /** A sprite to draw: its corners on the picture, and how far it is */
    struct FSpriteQuad
    {
        /** The entity */
        FEntity Entity;

        /** The texture, or null */
        const class MTexture* Texture = nullptr;

        /** The corners on the picture, in the order of the texture's corners: top-left, top-right, bottom-right, bottom-left */
        FVector2 Corners[4]{};

        /** The tint */
        FColor Tint = FColor::White();

        /** How far from the camera, for sorting */
        float Depth = 0.0f;

        /** The draw order */
        int32 DrawOrder = 0;

        /** True when a corner is behind the camera */
        bool bBehind = false;
    };

private:
    /** Draws the panel: the scene strip, the tool bar, the picture with its overlays, and the mouse's work */
    void Draw();

    /** Draws the strip with the open scene */
    void DrawSceneStrip();

    /** Draws the bar of tools, snaps, view modes and the Show menu */
    void DrawToolBar();

    /** Draws what lies over the picture: markers, camera frames, the gizmo, the play banner and stats, the legend, the navigation gizmo. Size is the picture's size in UI pixels */
    void DrawOverlays(const class SUICanvas& Canvas, FVector2 Size);

    /** Draws the navigation gizmo and the view menu at the bottom left; true when the mouse is on them */
    bool DrawNavigation(const class SUICanvas& Canvas, FVector2 Size);

    /** Starts, follows and ends a drag of the gizmo; true while the mouse works the gizmo */
    bool UpdateGizmo(const class SUICanvas& Canvas);

    /** Draws a line every meter (or ten), and the axes, as the view sees them */
    void DrawGrid(class MRenderer& Renderer, FVector2 PictureSize) const;

    /** The sprites of the shown world as the view sees them, sorted for drawing */
    [[nodiscard]] TArray<FSpriteQuad> GatherSprites(MWorld& World, FVector2 PictureSize);

    /** The entity under the picture point Screen, or an invalid handle */
    [[nodiscard]] FEntity PickEntity(MWorld& World, FVector2 Screen);

    /** Draws the right-click menu: placing at the clicked spot, the selection's transform, folders and the view */
    void DrawContextMenu();

    /** Where Location shows on the canvas, in UI pixels */
    [[nodiscard]] FViewPoint ToCanvas(const FVector& Location) const;

    /** Draws Shape, a debug shape on the scene's plane, as lines in the view */
    void DrawDebugShape(const class SUICanvas& Canvas, const struct FDebugShape& Shape) const;

    /** The world axis that a rotation turns around in this view */
    [[nodiscard]] FVector GetRotationAxis() const;

    /** The end of the gizmo's handle along Axis from Origin, on the canvas; Length is the world length it stands for */
    [[nodiscard]] FVector2 GetHandleEnd(const FVector& Origin, const FVector& Axis, float& Length) const;

    /** Saves the shown things in the user's settings */
    void SaveShowFlags();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** Finds the sprites' textures, and draws the game while it plays */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The picture the world is drawn into */
    TUniquePtr<class MTexture> Picture;

    /** The size the picture must have, in pixels, from the last time the panel was drawn */
    FVector2 WantedPictureSize;

    /** The editor's camera */
    FEditorViewCamera View;

    /** The game's camera of the last picture, while playing */
    FCamera2D PlayCamera;

    /** True when the panel was drawn in this frame, so the picture is seen */
    bool bDrawn = false;

    /** The tool */
    EViewportTool Tool = EViewportTool::Move;

    /** The view mode */
    EViewMode Mode = EViewMode::Lit;

    /** True when moves snap to 16 cm */
    bool bSnapLocation = true;

    /** True when turns snap to 15 degrees */
    bool bSnapRotation = true;

    /** True when scales snap to 0.25 */
    bool bSnapScale = false;

    /** The shown things */
    bool bShowGrid = true;

    /** The world point that was right-clicked, where Place Here puts entities */
    FVector ContextPoint{};

    /** The folder name typed in the menu's Group into Folder */
    FString GroupFolder;

    /** The scene document's open count when the view last followed a scene's plane */
    uint64 SeenOpenCount = UINT64_MAX;
    bool bShowSprites = true;
    bool bShowIcons = true;
    bool bShowCameraFrames = true;
    bool bShowBounds = true;

    /** The saved shown things */
    TSetting<FString> ShowSetting;

    /** The gizmo part being dragged */
    EGizmoPart Dragging = EGizmoPart::None;

    /** The entity being dragged */
    FEntity DragEntity;

    /** Where the drag started, on the canvas */
    FVector2 DragStart;

    /** The entity's world and local transforms when the drag started */
    FTransform DragStartWorld;
    FTransform DragStartLocal;

    /** The other selected entities that a move carries along, with their world transforms when the drag began */
    TArray<FEntity> DragOthers;
    TArray<FTransform> DragOthersStart;

    /** True when the drag's transaction is open */
    bool bDragTransaction = false;

    /** The number of sprites drawn in the last picture */
    int32 DrawnSprites = 0;
};
