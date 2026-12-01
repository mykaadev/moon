#pragma once

#include "CoreMinimal.h"

// A corner of a triangle that MRenderer::DrawTriangles draws
struct FRenderVertex final
{
    /** Where it is, in screen pixels */
    FVector2 Position;

    /** Its color, which multiplies the texture */
    FColor Color = FColor::White();

    /** The point of the texture, from 0 to 1 across and down */
    FVector2 TextureCoordinate{};
};
