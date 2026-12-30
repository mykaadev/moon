#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Editor/Thumbnails/Types/FAssetThumbnailData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Thumbnails/Types/ThumbnailsTypes.h"
#include "EditorFramework/Views/Objects/MWorldPainter.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "World/Objects/MWorld.h"

// What the editor loaded to picture assets, shared by panels, drawn one at a time
class MAssetThumbnailsTool final : public MEditorTool
{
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

    /** The picture of Entry; the icon of its type while workers read what it needs */
    [[nodiscard]] FAssetThumbnailView Describe(const struct FAssetEntry& Entry);

    /** The texture of the asset Id, loaded now the first time; null when it cannot load */
    [[nodiscard]] TSharedPtr<class ATextureAsset> FindPicture(FAssetId Id);

    /** The sound of the asset Id, loaded once; null when it cannot be read */
    [[nodiscard]] TSharedPtr<class ASoundAsset> FindSound(FAssetId Id);

    /** The waveform of the sound Entry, made once by a worker; empty until then */
    [[nodiscard]] TArray<float> FindWaveform(const struct FAssetEntry& Entry);

    /** Shows the flipbook Entry's frame of now in View: its sheet, and the frame's part of it */
    void ShowFlipbook(const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** Shows the prefab Entry in View: its sprites side by side, else a drawing of its meshes */
    void ShowPrefab(const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** Shows the texture Texture in View, times Tint, once a worker read it */
    void ShowTexture(FAssetId Texture, FColor Tint, FAssetThumbnailView& View);

    /** True while a worker still makes a waveform */
    [[nodiscard]] bool IsLoading() const;

    /** Forgets the sounds, and the textures that could not load, whose files changed, so they are read again */
    void ForgetChanged();

private: // Types
    /** A mesh or prefab drawn into a picture, or waiting to be */
    struct FDrawnAsset final
    {
        /** The picture it is drawn into */
        TUniquePtr<ATextureAsset> Picture;

        /** For a mesh, a world that holds only it, made while it waits */
        TUniquePtr<MWorld> Preview;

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
    /** The texture of the asset Id once a worker read it, which this asks for; null until then, and when it cannot load */
    [[nodiscard]] TSharedPtr<class ATextureAsset> RequestPicture(FAssetId Id);

    /** Shows the prefab Entry's sprites in View, as the prefab places them, fitted into a square, once all are read; false when it has none to show */
    [[nodiscard]] bool ShowSprites(const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** Shows the picture of the mesh or prefab Entry drawn in View, asking for it until drawn */
    void ShowDrawn(const struct FAssetEntry& Entry, bool bPrefab, FAssetThumbnailView& View);

    /** The drawn picture of mesh or prefab Id on Background, or null while undrawn */
    [[nodiscard]] const class ATextureAsset* FindDrawn(FAssetId Id, bool bPrefab, FColor Background);

    /** The world that Asset shows, or null when it has none now */
    [[nodiscard]] class MWorld* FindWorld(FAssetId Id, FDrawnAsset& Asset);

    /** True when every mesh of World is loaded; asks for those that are not */
    [[nodiscard]] bool AreMeshesLoaded(class MWorld& World) const;

    /** Draws Asset's world into its picture */
    void Draw(class MRenderer& Renderer, FDrawnAsset& Asset, class MWorld& World);

    /** Draws everything again when meshes were read again or prefabs forgotten, as their files changed */
    void ForgetDrawn();

private: // Variables
    /** The size of each drawn picture, in pixels */
    static constexpr float PictureSize = 192.0f;

    /** The share of the asset's box that the view frames; a smaller box brings the view nearer */
    static constexpr float FramedShare = 0.9f;

    /** How many frames each picture is drawn in, so what the renderer keeps settles */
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

    /** Draws the pictures */
    MWorldPainter Painter;

    /** The reload count of the render assets and the prefab forget count the pictures were drawn at */
    uint32 AssetReloads = 0;
    uint64 PrefabForgets = 0;
};
