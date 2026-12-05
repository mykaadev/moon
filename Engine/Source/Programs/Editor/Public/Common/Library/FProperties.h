#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"

// The property grid's library: which properties of a reflected struct show and in which rows,
// whether a value differs from its default or a prefab's, what a read-only value or a picker
// says, and writing a value, picking one from a menu, or setting one back. The grid draws the
// rows and hands each change here
class FProperties final
{
public: // Functions
    FProperties() = delete;

    /** The rows of Struct's properties in Object, in the grid's order: those without a category, then each category under its header; structs with theirs, indented */
    [[nodiscard]] static TArray<FPropertyRowView> BuildRows(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context);

    /** How many visible values in Object differ from their defaults, or from Base's */
    [[nodiscard]] static int32 CountChanged(const FStructInfo& Struct, const void* Object, const void* Base = nullptr);

    /** True when at least one property of Object shows with Context's search and filter */
    [[nodiscard]] static bool HasShown(const FStructInfo& Struct, const void* Object, const FPropertyGridContext& Context);

    /** What a picker row shows: an enum's value, an asset's file or an entity's name, and the menu of choices */
    [[nodiscard]] static FPropertyPickerView DescribePicker(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** True when the row is an asset field that takes the asset whose id is Payload: one of its kind */
    [[nodiscard]] static bool CanDrop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload);

    /** Sets an asset field to the asset whose id is Payload, after BeforeWrite; false when it does not take it */
    static bool Drop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload, const TFunction<void()>& BeforeWrite);

    /** Sets a picker row's value to its menu's choice Index, after BeforeWrite; false when nothing changes */
    static bool Pick(const FPropertyRowView& Row, const FPropertyGridContext& Context, int32 Index, const TFunction<void()>& BeforeWrite);

    /** Writes Edited into Value after BeforeWrite, so the value from before can be kept */
    template <typename ValueType>
    static bool Write(void* Value, ValueType&& Edited, const TFunction<void()>& BeforeWrite)
    {
        BeforeWrite();
        *static_cast<std::remove_cvref_t<ValueType>*>(Value) = Forward<ValueType>(Edited);
        return true;
    }

    /** A rotation's roll, pitch and yaw in degrees, and writing them back */
    static void GetAngles(const void* Value, float OutAngles[3]);
    static bool SetAngles(void* Value, const float Angles[3], const TFunction<void()>& BeforeWrite);

    /** Sets the row's value back to its default, or to the prefab's, after OnBeforeEdit hears of it */
    static bool Reset(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Adds an element with its defaults at the end of the list of a List row, after OnBeforeEdit hears of the change to the list */
    static bool AppendElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Removes the element of an element row from its list, after OnBeforeEdit hears of the change to the list */
    static bool RemoveElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Moves the element of an element row to index To of its list, after OnBeforeEdit hears of the change to the list */
    static bool MoveElement(const FPropertyRowView& Row, int32 To, const FPropertyEditFunction& OnBeforeEdit);

    /** The function that tells OnBeforeEdit about a change to the row's value */
    [[nodiscard]] static TFunction<void()> MakeBeforeWrite(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

private:
    /** The assets a property's picker offers, in its menu's order after None */
    [[nodiscard]] static TArray<struct FAssetEntry> GetAssetChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context);
};
