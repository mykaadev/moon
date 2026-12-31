#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// Draws a small world of a tool into a picture, such as a model on its own. Previews and thumbnails are made with it
class MWorldPainter final
{
public: // Functions
    /** Draws with the assets of InApplication */
    explicit MWorldPainter(class MApplication& InApplication);

    /** Releases what draws */
    ~MWorldPainter();

    MWorldPainter(const MWorldPainter&) = delete;
    MWorldPainter& operator=(const MWorldPainter&) = delete;

    /** A world with only the model Mesh at its origin, in Material or in its own materials without one */
    [[nodiscard]] static TUniquePtr<class MWorld> MakeWorld(FAssetId Mesh, FAssetId Material = {});

    /** Draws World as Frame says into Picture, which it makes Size pixels big, over Background; false when there is no such picture */
    [[nodiscard]] bool Draw(class MRenderer& Renderer, TUniquePtr<class ATextureAsset>& Picture, FVector2 Size, MWorld& World, const struct FRenderFrame& Frame, FColor Background);

private: // Variables
    /** Has the assets */
    MApplication& Application;

    /** Draws the worlds; made for the first picture */
    TUniquePtr<class MWorldRenderer> WorldRenderer;
};
