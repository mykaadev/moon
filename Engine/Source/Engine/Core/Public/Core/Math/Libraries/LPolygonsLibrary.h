#pragma once

#include "Core/Containers/Types/TArray.h"
#include "Core/Containers/Types/TArrayView.h"
#include "Core/Math/Types/FVector2.h"

// Flat outlines: which points they hold, and the triangles that fill them
class LPolygonsLibrary final
{
public: // Functions
    LPolygonsLibrary() = delete;

    /** The triangles that fill the outline Points, three numbers of them each, all turning from Y to X. The outline may
     * turn either way and bend inward, but not cross itself */
    [[nodiscard]] static TArray<uint32> Fill(TArrayView<const FVector2> Points);

    /** True when Point is inside the outline Points */
    [[nodiscard]] static bool IsInside(TArrayView<const FVector2> Points, FVector2 Point);

    /** The area inside the outline Points, above 0 when it turns from X to Y */
    [[nodiscard]] static float GetArea(TArrayView<const FVector2> Points);

    /** True when two sides of the outline Points cross */
    [[nodiscard]] static bool CrossesItself(TArrayView<const FVector2> Points);

private: // Functions
    /** Twice the area of the triangle A, B, C, above 0 when it turns from X to Y */
    [[nodiscard]] static float GetTurn(FVector2 A, FVector2 B, FVector2 C);
};
