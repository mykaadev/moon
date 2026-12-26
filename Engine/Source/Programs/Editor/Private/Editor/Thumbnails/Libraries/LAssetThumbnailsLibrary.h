#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"
#include "Editor/Thumbnails/Types/FAssetThumbnailData.h"
#include "EditorFramework/Thumbnails/Types/ThumbnailsTypes.h"

// Pictures of what assets are, drawn to fit each asset type
class LAssetThumbnailsLibrary final
{
public: // Functions
    LAssetThumbnailsLibrary() = delete;

    /** The picture of Entry; the icon of its type while workers read what it needs */
    [[nodiscard]] static FAssetThumbnailView Describe(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** The texture of the asset Id, loaded now the first time; null when it cannot load */
    [[nodiscard]] static TSharedPtr<class ATextureAsset> FindPicture(class MEditor& Editor, FAssetId Id);

    /** The sound of the asset Id, loaded once; null when it cannot be read */
    [[nodiscard]] static TSharedPtr<class ASoundAsset> FindSound(class MEditor& Editor, FAssetId Id);

    /** True while a worker still makes a waveform */
    [[nodiscard]] static bool IsLoading(const class MEditor& Editor);

    /** Forgets the sounds, and the textures that could not load, whose files changed, so they are read again */
    static void ForgetChanged(class MEditor& Editor);

private:
    /** The texture of the asset Id once a worker read it, which this asks for; null until then, and when it cannot load */
    [[nodiscard]] static TSharedPtr<class ATextureAsset> RequestPicture(class MEditor& Editor, FAssetId Id);

    /** The waveform of the sound Entry, made once by a worker; empty until then */
    [[nodiscard]] static TArray<float> FindWaveform(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** Shows the flipbook Entry's frame of now in View: its sheet, and the frame's part of it */
    static void ShowFlipbook(class MEditor& Editor, const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** Shows the prefab Entry's sprites in View, as the prefab places them, fitted into a square, once all are read; false when it has none to show */
    [[nodiscard]] static bool ShowPrefab(class MEditor& Editor, const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** Shows the picture of the mesh or prefab Entry drawn in View, asking for it until drawn */
    static void ShowDrawn(class MEditor& Editor, const struct FAssetEntry& Entry, bool bPrefab, FAssetThumbnailView& View);

    /** What was loaded to picture assets, held by the thumbnails tool */
    [[nodiscard]] static FAssetThumbnailData& GetData(const class MEditor& Editor);
};
