#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "Thumbnails/Data/FAssetThumbnailData.h"

// What the editor loaded to picture assets, as a tool: the panels share it, and it lets go of
// the textures and sounds when it goes, before the renderer does. It also draws meshes and
// prefabs made of meshes into small pictures of their own, one at a time, as the panels ask
// for them: once their meshes are loaded, from the front and a little above and to the side
class MAssetThumbnailsTool final : public MEditorTool
{
    friend class FAssetThumbnails;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Thumbnails");

    /** The asset pictures of InEditor */
    explicit MAssetThumbnailsTool(class MEditor& InEditor);

    /** Lets go of the drawn pictures and of the renderer's copy of their meshes */
    ~MAssetThumbnailsTool() override;

    //~ Begin MEditorTool
    void Render(class MRenderer& Renderer) override;
    //~ End MEditorTool

private: // Types
    /** A mesh or prefab drawn into a picture, or waiting to be */
    struct FDrawnAsset final
    {
        /** The picture it is drawn into */
        TUniquePtr<class MTexture> Picture;

        /** For a mesh, a world that holds only it, made while it waits */
        TUniquePtr<class MWorld> Preview;

        /** True for a prefab, whose world the prefab library holds */
        bool bPrefab = false;

        /** The color behind it: its tile's, so the picture sits on the tile */
        FColor Background;

        /** How many frames it was drawn in; it shows once the last of them is done */
        int32 DrawnFrames = 0;

        /** True once its picture was drawn in full, so it shows while it is drawn again */
        bool bShown = false;

        /** How many frames it waited for its meshes */
        int32 WaitedFrames = 0;

        /** True when it cannot be drawn: no meshes, or they never loaded */
        bool bFailed = false;
    };

private: // Functions
    /**
     * The drawn picture of the mesh or prefab Id on Background, or null while it is not drawn yet; asks for it to be
     * drawn, again when Background changed
     */
    [[nodiscard]] const class MTexture* FindDrawn(FAssetId Id, bool bPrefab, FColor Background);

    /** The world that Asset shows, or null when it has none now */
    [[nodiscard]] class MWorld* FindWorld(FAssetId Id, FDrawnAsset& Asset);

    /** True when every mesh of World is loaded; asks for those that are not */
    [[nodiscard]] bool AreMeshesLoaded(class MWorld& World) const;

    /** Draws Asset's world into its picture */
    void Draw(class MRenderer& Renderer, FDrawnAsset& Asset, class MWorld& World);

    /** Draws everything again when meshes were read again or prefabs forgotten, as their files changed */
    void ForgetChanged();

private: // Variables
    /** The size of each drawn picture, in pixels */
    static constexpr float PictureSize = 192.0f;

    /**
     * The share of the asset's box that the view frames. Framing keeps the whole box in view, corners included, which
     * already leaves a margin around the asset; a smaller box brings it nearer
     */
    static constexpr float FramedShare = 0.9f;

    /** How many frames each picture is drawn in, so what the renderer keeps from frame to frame settles */
    static constexpr int32 FramesToDraw = 3;

    /** How many frames a picture waits for its meshes before it gives up */
    static constexpr int32 FramesToWait = 1200;

    /** The editor */
    class MEditor& Editor;

    /** What was loaded to picture assets */
    FAssetThumbnailData Data;

    /** The meshes and prefabs drawn or waiting, by id */
    TMap<FAssetId, FDrawnAsset> Drawn;

    /** The ids waiting to be drawn, the oldest first */
    TArray<FAssetId> Queue;

    /** Draws the meshes into the pictures */
    TUniquePtr<class MWorldRenderer> WorldRenderer;

    /** The reload count of the render assets and the prefab forget count the pictures were drawn at */
    uint32 AssetReloads = 0;
    uint64 PrefabForgets = 0;
};
