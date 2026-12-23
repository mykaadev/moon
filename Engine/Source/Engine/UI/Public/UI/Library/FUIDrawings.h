#pragma once

#include "CoreMinimal.h"

// Icons that are drawn from a line of text, so that any module can bring its own without a font. The text is like the path
// of an SVG, on a square of 24 by 24 with y down: "M x y" goes to a place, "L x y" draws a line there, "C x y x y x y" a
// curve with two handles, "Z" goes back to where the line began, and "O x y r" draws a circle
class FUIDrawings final
{
public: // Functions
    FUIDrawings() = delete;

    /** How long the sides of the square are that drawings are made on */
    static constexpr float Size = 24.0f;

    /** The lines of Drawing, each a list of places; one that goes around ends where it began. Fails when it cannot be read */
    [[nodiscard]] static TResult<TArray<TArray<FVector2>>> Read(FStringView Drawing);
};
