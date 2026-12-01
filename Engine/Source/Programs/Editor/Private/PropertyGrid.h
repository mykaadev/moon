#pragma once

#include "CoreMinimal.h"
#include "Reflection/Reflection.h"

// Draws the properties of a reflected struct as rows of labels and fields: a checkbox for a
// bool, number fields for numbers and vectors, roll, pitch and yaw for a rotation, a picker
// for a color or an asset. Read-only properties show greyed; a property that differs from its
// default has a button that resets it. Structs inside show their own properties, indented
//
//     if (SPropertyGrid::Draw("Sprite", FReflection::GetStruct<FSpriteComponent>(), &Sprite, &Assets)) { ... }
class SPropertyGrid final
{
public: // Functions
    SPropertyGrid() = delete;

    /** Draws Object's visible properties; Id keeps their fields apart from other grids. Assets names asset ids, or is null. True when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object, const class MAssetRegistry* Assets);

private:
    /** Draws the properties of Struct in Object, Depth steps in; true when one changed */
    [[nodiscard]] static bool DrawProperties(FStringView Id, const FStructInfo& Struct, void* Object, const class MAssetRegistry* Assets, int32 Depth);

    /** Draws the field of one property's value, Width pixels wide; true when it changed */
    [[nodiscard]] static bool DrawValue(FStringView Id, const FPropertyInfo& Property, void* Value, const class MAssetRegistry* Assets, float Width);

    /** Draws Count number fields side by side over Values, sharing Width pixels; true when one changed */
    [[nodiscard]] static bool DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit, const FPropertyInfo& Property, float Width);
};
