#pragma once

#include "Particles/Types/FParticleGradient.h"

// The field of a gradient: a bar with its colors and a mark for each, and the fields of the chosen one
class WParticleGradientWidget final
{
public: // Functions
    WParticleGradientWidget() = delete;

    /** Draws the field of Gradient, Width pixels wide; true when it changed */
    [[nodiscard]] static bool Draw(FStringView Id, FParticleGradient& Gradient, const struct FPropertyRowView& Row, const struct FPropertyGridContext& Context, float Width);

private:
    /** Draws the bar and the marks below it, which the mouse moves. Chosen is the color whose fields show */
    [[nodiscard]] static bool DrawBar(FParticleGradient& Gradient, int32& Chosen, float Width);
};
