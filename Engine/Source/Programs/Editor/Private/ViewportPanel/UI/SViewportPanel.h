#pragma once

#include "CoreMinimal.h"
#include "Menus/Library/FMenus.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "Rendering/Library/FRenderViews.h"
#include "ViewportPanel/Data/FViewportData.h"
#include "ViewportPanel/Library/FViewport.h"

// The Viewport panel: document tabs, a tool bar, and one, two or four panes
class SViewportPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Viewport;

    /** The viewport of InEditor */
    explicit SViewportPanel(class MEditor& InEditor);

    /** Releases the pictures, the badges and the world renderer */
    ~SViewportPanel() override;

    /** Draws the shown world into the picture, once per frame after the panels were laid out */
    void Render(class MRenderer& Renderer) override;

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] FVector GetViewCenter() const;

    /** The panes and their cameras, to restore after a restart */
    [[nodiscard]] FViewportViews WriteViews() const { return FViewport::WriteViews(Data); }

    /** Takes back the panes and cameras that WriteViews gave */
    void ReadViews(const FViewportViews& Views) { FViewport::ReadViews(Data, Editor, Views); }

    /** Chooses the tool */
    void SetTool(EViewportTool Tool);

private:
    /** What a pane keeps to draw: its picture, its frozen culling view and its overlay */
    struct FPaneRender final
    {
        /** The picture the world is drawn into */
        TUniquePtr<class MTexture> Picture;

        /** The view its camera culls by while culling is frozen, or unset */
        TOptional<FFrozenCulling> Frozen;

        /** What it draws over its picture in this frame */
        FViewportOverlayView Overlay;
    };

    /** Draws the panel: the scene strip, the tool bar, then each pane */
    void Draw();

    /** Draws a menu that the library built, and hands what was chosen back to it */
    void DrawMenu(const TArray<FMenuItem>& Items);

    /** Pane Index's picture, or null before it is made */
    [[nodiscard]] class MTexture* GetPicture(int32 Index) const;

    /** Draws pane Index at Size with its overlays and the mouse's work */
    [[nodiscard]] bool DrawPane(int32 Index, FVector2 Size, bool bSplit);

    /** Hands the mouse and keys over the active pane to the viewport */
    [[nodiscard]] bool HandlePaneInput(const class SUICanvas& Canvas, bool bOverNavigation);

    /** Draws the game's debug words and UI over pane Index's picture */
    void DrawGameUI(const class SUICanvas& Canvas, int32 Index);

    /** Outlines pane Index while a placeable asset is dragged, and places it when dropped */
    void DrawDrop(const class SUICanvas& Canvas, int32 Index, FVector2 Size);

    /** Tints the pane under a drag and says in a pill at its top what letting go does */
    void DrawDropPill(const class SUICanvas& Canvas, FVector2 Size, FStringView Action);

    /** Makes the current pane's overlay for this frame and draws its words, gizmo and legend */
    void DrawOverlays(const class SUICanvas& Canvas, FVector2 Size);

    /** Draws the banner, the frame and the stats while the game plays */
    void DrawPlayOverlay(const class SUICanvas& Canvas, FVector2 Size);

    /** Draws the navigation disc and the view label at the bottom left; true when the mouse is on them */
    [[nodiscard]] bool DrawNavigation(const class SUICanvas& Canvas, FVector2 Size);

    /** Draws a small tooltip with its bottom-left corner at BottomLeft: Text, then Key */
    void DrawNavigationTip(const class SUICanvas& Canvas, FVector2 BottomLeft, FStringView Text, FStringView Key);

    /** Draws the view's name, which opens the pane's view menu, from LeftMiddle */
    [[nodiscard]] bool DrawViewLabel(const class SUICanvas& Canvas, FVector2 LeftMiddle);

    /** Draws the strip with a tab for each open document, then the prefab strips */
    void DrawSceneStrip();

    /** Draws a tab for each open document and the + that opens another scene */
    void DrawDocumentTabs(const FSceneStripView& Strip);

    /** The width of Tab: its icon, its name and the room of its close mark */
    [[nodiscard]] static float GetTabWidth(const FDocumentTabView& Tab);

    /** Draws document tab Index from Left, Width wide, and acts on its clicks while the mouse is on it */
    void DrawDocumentTab(const class SUICanvas& Canvas, const FDocumentTabView& Tab, int32 Index, float Left, float Width,
        bool bHovered);

    /** Draws the strip under the tabs while a prefab tab is active */
    void DrawPrefabStrip(const FPrefabStripView& Prefab);

    /** Draws the strip that names the piloted camera, with the way out */
    void DrawPilotStrip(const FSceneStripView& Strip);

    /** Draws the bar of tools, snaps, gizmo space, view, view modes and the Show menu */
    void DrawToolBar();

    /** Draws the location, rotation and scale snaps, each with a menu of sizes */
    void DrawSnaps();

    /** Draws the view modes, the Show menu and the layout button, right-aligned */
    void DrawModeBar();

    /** Draws the shown world into Picture as the current pane sees it */
    void RenderPane(class MRenderer& Renderer, FPaneRender& Pane);

    /** Draws the game as it draws itself, through its camera, into the current picture */
    void RenderGame(class MRenderer& Renderer, class MGame& Game, FVector2 PictureSize, TOptional<FFrozenCulling>& Frozen);

    /** Draws the edit world as the current pane sees it, with its overlay and sprites */
    void RenderEditView(class MRenderer& Renderer, TOptional<FFrozenCulling>& Frozen);

    /** Starts the current pane's scene in view Mode and draws meshes, drop preview and debug */
    void RenderScene(class MRenderer& Renderer, const struct FRenderViewDesc& Mode, TOptional<FFrozenCulling>& Frozen);

    /** Draws the sprite quads, textured, or as outlines when bWireframe */
    void DrawSpriteQuads(class MRenderer& Renderer, const TArray<FSpriteQuad>& Quads, bool bWireframe);

    /** Makes WorldRenderer's meshes follow the editor's rules with bEdit, else the game's */
    void UseMeshRules(bool bEdit);

    /** Draws a ring around the selection while the game shows through its camera */
    void DrawPlaySelection(class MRenderer& Renderer);

    /** Draws the current pane's overlay lines and the shared marks into the scene */
    void DrawSceneOverlay(class MRenderer& Renderer);

    /** Draws the shared markers: badges on lights and cameras, dots elsewhere */
    void DrawMarkers(class MRenderer& Renderer);

    /** Makes the badge textures again when their size in pixels changed; returns that size */
    int32 MakeBadgeTextures(class MRenderer& Renderer);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The viewport's state */
    FViewportData Data;

    /** Draws the shown world as the game draws itself while it plays, else as the editor sees it */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The rules WorldRenderer's meshes last followed: 0 for the game's */
    uint64 MeshRules = ~0ull;

    /** What each pane keeps to draw, by pane */
    TArray<FPaneRender> PaneRenders;

    /** The panes drawn in this frame, whose pictures are seen */
    TArray<int32> DrawnPanes;

    /** The marks every pane draws in this frame, made once for all of them */
    FViewportOverlayView Marks;

    /** Each badge picture's texture, by picture */
    TStaticArray<TUniquePtr<class MTexture>, static_cast<int32>(EBadgePicture::Count)> BadgeTextures;

    /** The badge textures' size in pixels; 0 before they are made */
    int32 BadgeTextureSize = 0;
};
