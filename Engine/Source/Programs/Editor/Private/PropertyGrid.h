#pragma once

#include "CoreMinimal.h"
#include "Reflection/Reflection.h"
#include "UI/UIIcon.h"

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

// What the grid needs to name values that point elsewhere, and which properties it shows
struct FPropertyGridContext final
{
    /** The project's assets, for asset ids, or null */
    const class MAssetRegistry* Assets = nullptr;

    /** The world of the drawn object, for entity references, or null */
    class MWorld* World = nullptr;

    /** Only the properties whose names hold this text, or every one when empty */
    FStringView Search{};

    /** Only the properties that differ from their defaults */
    bool bChangedOnly = false;

    /** Told when a property's label is right-clicked, with the property's path from the drawn struct, such as "Local.Location"; may be null */
    TFunction<void(FStringView Path)> OnContextMenu{};

    /** The values a changed value differs from, such as a prefab's: an instance of the drawn struct. Null: the struct's defaults */
    const void* Base = nullptr;

    /** True for a property, by its path, whose value differs between the entities edited together; null while one entity is edited */
    TFunction<bool(FStringView Path)> IsMixed{};

    /** Told when the "Multiple Values" of a property is clicked, with its path, so its field shows from then on */
    TFunction<void(FStringView Path)> OnRevealMixed{};
};

// Draws the properties of a reflected struct as rows of labels and fields, grouped by their
// Category under small headers. A dot before a label marks a value that differs from its
// default, and the arrow at the row's end sets it back. Numbers and vectors are fields, with
// the axes' colors on their edges; a number limited on both sides is a slider; a rotation
// shows roll, pitch and yaw; an enum, an asset or an entity opens a menu; a color is a
// swatch with its "#RRGGBBAA" text. A read-only value shows behind a lock, with "not saved"
// when it is transient. Structs inside show their own properties, indented. OnBeforeEdit hears
// of each change before it is written, so the state from before can be kept for undo
//
//     if (SPropertyGrid::Draw("Sprite", FReflection::GetStruct<FSpriteComponent>(), &Sprite, {.Assets = &Assets, .World = &World})) { ... }
class SPropertyGrid final
{
public: // Functions
    SPropertyGrid() = delete;

    /** Draws Object's visible properties that the context's filters let through; Id keeps their fields apart from other grids. True when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit = {});

    /** How many visible properties of Object, and of the structs in it, differ from Base's, or from the defaults without one */
    [[nodiscard]] static int32 CountChanged(const FStructInfo& Struct, const void* Object, const void* Base = nullptr);

    /** True when Struct has a visible property that the context's filters let through */
    [[nodiscard]] static bool HasShown(const FStructInfo& Struct, const void* Object, const FPropertyGridContext& Context);

private:
    /** Draws the properties of Struct in Object, Depth steps in, their paths after PathPrefix; true when one changed */
    [[nodiscard]] static bool DrawProperties(FStringView Id, FStringView PathPrefix, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth, const FPropertyEditFunction& OnBeforeEdit);

    /** True when Property passes the context's filters, or a property inside it does */
    [[nodiscard]] static bool IsShown(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const FPropertyGridContext& Context);

    /** Draws the field of one property's value, Width pixels wide, and calls BeforeWrite before changing it; true when it changed */
    [[nodiscard]] static bool DrawValue(FStringView Id, const FPropertyInfo& Property, void* Value, const FPropertyGridContext& Context, float Width, const TFunction<void()>& BeforeWrite);

    /** Draws a read-only value: a lock, its text, and "not saved" when transient */
    static void DrawReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context);

    /** Draws Count number fields side by side over Values, sharing Width pixels, each with its axis's color; true when one changed */
    [[nodiscard]] static bool DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit, const FPropertyInfo& Property, float Width);

    /** Draws a field-like button with an icon, a label and an arrow, Width pixels wide, pink when bMissing; true in the frame it is clicked */
    [[nodiscard]] static bool DrawPicker(FStringView Id, EUIIcon Icon, FStringView Label, bool bMissing, float Width);

    /** True when Property holds the same value in Object as in Base, or its default without a Base */
    [[nodiscard]] static bool IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base);

    /** Calls BeforeWrite, then puts Edited into Value; true */
    template <typename ValueType>
    static bool Write(void* Value, ValueType&& Edited, const TFunction<void()>& BeforeWrite)
    {
        BeforeWrite();
        *static_cast<std::remove_cvref_t<ValueType>*>(Value) = Forward<ValueType>(Edited);
        return true;
    }
};
