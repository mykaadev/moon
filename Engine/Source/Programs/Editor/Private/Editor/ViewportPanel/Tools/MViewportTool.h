#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Types/FViewportData.h"
#include "Editor/ViewportPanel/Types/FViewportPaneRender.h"
#include "Editor/ViewportPanel/Widgets/WViewportPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Viewport panel: document tabs, a tool bar, and one, two or four panes
class MViewportTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Viewport;

    /** The viewport of InEditor */
    explicit MViewportTool(class MEditor& InEditor);

    /** Releases the pictures, the badges and the world renderer */
    ~MViewportTool() override;

    /** Draws the shown world into the picture, once per frame after the panels were laid out */
    void Render(class MRenderer& Renderer) override;

    /** The world point at the middle of the view, on the ground */
    [[nodiscard]] FVector GetViewCenter() const;

    /** The panes and their cameras, to restore after a restart */
    [[nodiscard]] FViewportViews WriteViews() const { return LViewportLibrary::WriteViews(Data); }

    /** Takes back the panes and cameras that WriteViews gave */
    void ReadViews(const FViewportViews& Views) { LViewportLibrary::ReadViews(Data, Editor, Views); }

    /** Chooses the tool */
    void SetTool(EViewportTool Tool);

private:
    /** Draws the shown world into Picture as the current pane sees it */
    void RenderPane(class MRenderer& Renderer, FViewportPaneRender& Pane);

    /** Draws the game as it draws itself, through its camera, into the current picture */
    void RenderGame(class MRenderer& Renderer, class MGame& Game, FVector2 PictureSize, TOptional<FFrozenCulling>& Frozen);

    /** Draws the edit world as the current pane sees it, with its overlay and sprites */
    void RenderEditView(class MRenderer& Renderer, TOptional<FFrozenCulling>& Frozen);

    /** Starts the current pane's scene in view Mode and draws meshes, drop preview and debug. Gives the tiles, which are drawn among the sprites */
    TArray<struct FRenderTiles> RenderScene(class MRenderer& Renderer, const struct FRenderViewDesc& Mode, TOptional<FFrozenCulling>& Frozen);

    /** Draws the sprite quads, textured, or as outlines when bWireframe */
    void DrawSpriteQuads(class MRenderer& Renderer, TArrayView<const FSpriteQuad> Quads, bool bWireframe);

    /** Makes WorldRenderer's meshes follow the editor's rules with bEdit, else the game's */
    void UseMeshRules(bool bEdit);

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
    TArray<FViewportPaneRender> PaneRenders;

    /** The panes drawn in this frame, whose pictures are seen */
    TArray<int32> DrawnPanes;

    /** The marks every pane draws in this frame, made once for all of them */
    FViewportOverlayView Marks;

    /** Each badge picture's texture, by picture */
    TMap<FName, TUniquePtr<class ATextureAsset>> BadgeTextures;
    TUniquePtr<ATextureAsset> RingTexture;

    /** The badge textures' size in pixels; 0 before they are made */
    int32 BadgeTextureSize = 0;

    /** Draws the panel */
    WViewportPanelWidget Widget;
};
