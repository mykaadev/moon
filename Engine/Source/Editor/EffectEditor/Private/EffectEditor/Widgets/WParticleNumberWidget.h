#pragma once

#include "Particles/Types/FParticleNumber.h"

// The field of a number of an effect: one number, two, a curve, or a value of the effect, and a menu that switches between them
class WParticleNumberWidget final
{
public: // Functions
    WParticleNumberWidget() = delete;

    /** Draws the field of Number, Width pixels wide; true when it changed */
    [[nodiscard]] static bool Draw(FStringView Id, FParticleNumber& Number, const struct FPropertyRowView& Row, const struct FPropertyGridContext& Context, float Width);

private:
    /** Draws the button that names the value, and the menu of the effect's values */
    [[nodiscard]] static bool DrawValue(FStringView Id, FParticleNumber& Number, const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width);

    /** Draws the menu of where the number comes from */
    [[nodiscard]] static bool DrawKinds(FStringView Id, FParticleNumber& Number);
};
