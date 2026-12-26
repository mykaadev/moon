#pragma once

#include "Core/CoreMinimal.h"
#include "Terrain/Types/FTerrainPaintImages.h"

// Keeps the paint of terrains as images made in code, and changes only the pixels that a brush touched
class MTerrainPaintImages final
{
public: // Functions
    /** Images that InLoader keeps */
    explicit MTerrainPaintImages(class MAssetLoader& InLoader)
        : Loader(InLoader)
    {
    }

    MTerrainPaintImages(const MTerrainPaintImages&) = delete;
    MTerrainPaintImages& operator=(const MTerrainPaintImages&) = delete;

    /** Lets go of every image */
    ~MTerrainPaintImages();

    /** Makes Held show the paint of Source. Images that no other terrain shows change in place */
    void Show(TSharedPtr<FTerrainPaintImages>& Held, const FTerrainPaintSource& Source);

    /** Lets Held go, and forgets its images once no terrain shows them */
    void Release(TSharedPtr<FTerrainPaintImages>& Held);

private: // Functions
    /** Draws the paint of Source into Images: the tiles that changed, or everything when the size did */
    void Draw(FTerrainPaintImages& Images, const FTerrainPaintSource& Source);

private: // Variables
    /** Keeps the images; the application owns it */
    class MAssetLoader& Loader;

    /** Every set of images that a terrain shows */
    TArray<TSharedPtr<FTerrainPaintImages>> Sets;
};
