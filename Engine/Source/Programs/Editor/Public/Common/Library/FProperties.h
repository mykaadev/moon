#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"

// The rows of a reflected struct's properties, whether each value differs from its default or
// a prefab's, what pickers offer, and every write: a value, a pick from a menu, a reset
class FProperties final
{
public: // Functions
    FProperties() = delete;

    /**
     * The rows of Struct's properties in Object, in the grid's order: those without a category, then each category
     * under its header; structs with theirs, indented
     */
    [[nodiscard]] static TArray<FPropertyRowView> BuildRows(
        FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context);

    /** How many visible values in Object differ from their defaults, or from Base's */
    [[nodiscard]] static int32 CountChanged(const FStructInfo& Struct, const void* Object, const void* Base = nullptr);

    /** True when at least one property of Object shows with Context's search and filter */
    [[nodiscard]] static bool HasShown(const FStructInfo& Struct, const void* Object, const FPropertyGridContext& Context);

    /** What a picker row shows: an enum's value, an asset's file or an entity's name, and the menu of choices */
    [[nodiscard]] static FPropertyPickerView DescribePicker(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** True when the row is an asset field that takes the asset whose id is Payload: one of its kind */
    [[nodiscard]] static bool CanDrop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload);

    /** Sets an asset field to the asset whose id is Payload, after OnBeforeEdit hears of it; false when it does not take it */
    static bool Drop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload,
                     const FPropertyEditFunction& OnBeforeEdit);

    /** Sets a picker row's value to its menu's choice Index, after OnBeforeEdit hears of it; false when nothing changes */
    static bool Pick(const FPropertyRowView& Row, const FPropertyGridContext& Context, int32 Index,
        const FPropertyEditFunction& OnBeforeEdit);

    /** The row's value, a ValueType */
    template <typename ValueType>
    [[nodiscard]] static const ValueType& Read(const FPropertyRowView& Row)
    {
        return *static_cast<const ValueType*>(Row.Value);
    }

    /** Writes Edited into the row's value after OnBeforeEdit hears of it, so the value from before can be kept */
    template <typename ValueType>
    static void Write(const FPropertyRowView& Row, ValueType&& Edited, const FPropertyEditFunction& OnBeforeEdit)
    {
        if (OnBeforeEdit)
        {
            OnBeforeEdit({.Path = Row.Path});
        }
        *static_cast<TRemoveCVRef<ValueType>*>(Row.Value) = Forward<ValueType>(Edited);
    }

    /** Writes a Name row from its text after OnBeforeEdit hears of it; false, with nothing written, when the text is not one of its names */
    static bool WriteText(const FPropertyRowView& Row, FStringView Text, const FPropertyEditFunction& OnBeforeEdit);

    /** A rotation row's roll, pitch and yaw in degrees, as X, Y and Z */
    [[nodiscard]] static FVector GetAngles(const FPropertyRowView& Row);

    /** Writes a rotation row from roll, pitch and yaw in degrees (X, Y and Z), after OnBeforeEdit hears of it */
    static void SetAngles(const FPropertyRowView& Row, const FVector& Angles, const FPropertyEditFunction& OnBeforeEdit);

    /** Sets the row's value back to its default, or to the prefab's, after OnBeforeEdit hears of it */
    static bool Reset(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Adds an element with its defaults at the end of the list of a List row, after OnBeforeEdit hears of the change to the list */
    static bool AppendElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Removes the element of an element row from its list, after OnBeforeEdit hears of the change to the list */
    static bool RemoveElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Moves the element of an element row to index To of its list, after OnBeforeEdit hears of the change to the list */
    static bool MoveElement(const FPropertyRowView& Row, int32 To, const FPropertyEditFunction& OnBeforeEdit);
};
