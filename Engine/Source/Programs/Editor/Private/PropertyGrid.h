#pragma once

#include "CoreMinimal.h"
#include "Reflection/Reflection.h"

// A change that the property grid is about to make
struct FPropertyEdit final
{
    /** The property's path from the drawn struct, such as "Local.Location" */
    FString Path;

    /** True when the property goes back to its default */
    bool bReset = false;
};

// Called before the grid writes a value, while the value from before is still there
using FPropertyEditFunction = TFunction<void(const FPropertyEdit& Edit)>;

// What the grid needs to name values that point elsewhere
struct FPropertyGridContext final
{
    /** The project's assets, for asset ids, or null */
    const class MAssetRegistry* Assets = nullptr;

    /** The world of the drawn object, for entity references, or null */
    class MWorld* World = nullptr;
};

// Draws the properties of a reflected struct as rows of labels and fields: a checkbox for a
// bool, number fields for numbers and vectors, roll, pitch and yaw for a rotation, a picker
// for a color or an asset. Read-only properties show greyed; a property that differs from its
// default has a button that resets it. Structs inside show their own properties, indented.
// OnBeforeEdit hears of each change before it is written, so the state from before can be
// kept for undo
//
//     if (SPropertyGrid::Draw("Sprite", FReflection::GetStruct<FSpriteComponent>(), &Sprite, {.Assets = &Assets, .World = &World})) { ... }
class SPropertyGrid final
{
public: // Functions
    SPropertyGrid() = delete;

    /** Draws Object's visible properties; Id keeps their fields apart from other grids. Context names assets and entities. True when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit = {});

private:
    /** Draws the properties of Struct in Object, Depth steps in, their paths after PathPrefix; true when one changed */
    [[nodiscard]] static bool DrawProperties(FStringView Id, FStringView PathPrefix, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws the field of one property's value, Width pixels wide, and calls BeforeWrite before changing it; true when it changed */
    [[nodiscard]] static bool DrawValue(FStringView Id, const FPropertyInfo& Property, void* Value, const FPropertyGridContext& Context, float Width, const TFunction<void()>& BeforeWrite);

    /** Calls BeforeWrite, then puts Edited into Value; true */
    template <typename ValueType>
    static bool Write(void* Value, ValueType&& Edited, const TFunction<void()>& BeforeWrite)
    {
        BeforeWrite();
        *static_cast<std::remove_cvref_t<ValueType>*>(Value) = Forward<ValueType>(Edited);
        return true;
    }

    /** Draws Count number fields side by side over Values, sharing Width pixels; true when one changed */
    [[nodiscard]] static bool DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit, const FPropertyInfo& Property, float Width);
};
