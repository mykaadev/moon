#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FImage.h"
#include "ViewportPanel/ViewportPanelTypes.h"

// The pictures of the viewport's badges on lights and cameras, painted in code at any size: a
// dark disc in a light ring with the picture inside
//
//     const FImage Sun = FViewportBadges::MakeBadgeImage(EBadgePicture::Sun, 28);
class FViewportBadges final
{
public: // Functions
    FViewportBadges() = delete;

    /** The badge of Picture as an image Size pixels square: a dark disc in a light ring with the picture inside, its corners clear */
    [[nodiscard]] static FImage MakeBadgeImage(EBadgePicture Picture, int32 Size);

private:
    /** Paints Color over Image where Distance, from a point in the badge's units to the edge of a shape, is below zero, blending the edge */
    static void PaintBadge(FImage& Image, FColor Color, const TFunction<float(FVector2)>& Distance);
};
