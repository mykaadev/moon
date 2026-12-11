#pragma once

#include "Assets/Library/FAssetTypes.h"
#include "CoreMinimal.h"
#include "Thumbnails/Data/FAssetThumbnailData.h"
#include "Thumbnails/ThumbnailsTypes.h"

// Pictures of what assets are: a texture itself, a flipbook's frame of now, a prefab's sprites,
// a sound's waveform, or the kind's icon
class FAssetThumbnails final
{
public: // Functions
    FAssetThumbnails() = delete;

    /** The picture of Entry, loading what it needs once */
    [[nodiscard]] static FAssetThumbnailView Describe(class MEditor& Editor, const struct FAssetEntry& Entry);

    /** The texture of the asset Id, loaded once; null when it cannot load */
    [[nodiscard]] static TSharedPtr<class MTexture> FindPicture(class MEditor& Editor, FAssetId Id);

    /** The sound of the asset Id, loaded once; null when it cannot be read */
    [[nodiscard]] static TSharedPtr<class MSound> FindSound(class MEditor& Editor, FAssetId Id);

    /** Forgets the sounds whose files changed, so they are read again; textures reload in place by themselves */
    static void ForgetChanged(class MEditor& Editor);

private:
    /** Shows the flipbook Entry's frame of now in View: its sheet, and the frame's part of it */
    static void ShowFlipbook(class MEditor& Editor, const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** Shows the prefab Entry's sprites in View, as the prefab places them, fitted into a square */
    static void ShowPrefab(class MEditor& Editor, const struct FAssetEntry& Entry, FAssetThumbnailView& View);

    /** What was loaded to picture assets, held by the thumbnails tool */
    [[nodiscard]] static FAssetThumbnailData& GetData(const class MEditor& Editor);
};
