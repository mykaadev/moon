#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// The rows of a reflected struct's properties, with change marks, picker choices and writes
class LPropertiesLibrary final
{
public: // Functions
    LPropertiesLibrary() = delete;

    /** The rows of Struct's properties in Object, in grid order, grouped by category */
    [[nodiscard]] static TArray<FPropertyRowView> BuildRows(
        FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context);

    /** The row of the property Path of Struct in Object, or nothing when it does not show */
    [[nodiscard]] static TOptional<FPropertyRowView> BuildRow(
        FStringView Id, const FStructInfo& Struct, void* Object, FStringView Path, const FPropertyGridContext& Context);

    /** A column for each property that the types of Rows have; one that two types share comes once */
    [[nodiscard]] static TArray<FPropertyColumnView> BuildColumns(TArrayView<const FPropertyTableRow> Rows);

    /** True when at least one property of Object shows with Context's search and filter */
    [[nodiscard]] static bool HasShown(const FStructInfo& Struct, const void* Object, const FPropertyGridContext& Context);

    /** What an asset field with Current shows while its menu is closed: a picker without choices, cheap to make */
    [[nodiscard]] static FPropertyPickerView DescribeAssetField(const FAssetId& Current, const FPropertyGridContext& Context);

    /** A picker of the assets of Type, or of all when empty, with Current in use; None first when bNone */
    [[nodiscard]] static FPropertyPickerView DescribeAssets(FName Type, const FAssetId& Current, const FPropertyGridContext& Context, bool bNone = true);

    /** What a picker row shows while its menu is closed; asset and entity rows leave the choices out */
    [[nodiscard]] static FPropertyPickerView DescribeField(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** What a picker row shows, and the menu of choices; make it only while the menu is open */
    [[nodiscard]] static FPropertyPickerView DescribePicker(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** The menu of types that a list row of values of any type can add */
    [[nodiscard]] static FPropertyPickerView DescribeTypes(const FPropertyRowView& Row);

    /** True when the row is an asset field that takes the asset whose id is Payload: one of its type */
    [[nodiscard]] static bool CanDrop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload);

    /** Sets an asset field to the asset id Payload after OnBeforeEdit; false when not taken */
    static bool Drop(const FPropertyRowView& Row, const FPropertyGridContext& Context, FStringView Payload,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Sets a picker row to menu choice Index after OnBeforeEdit; false when nothing changes, neither in it nor in others edited with it */
    static bool Pick(const FPropertyRowView& Row, const FPropertyGridContext& Context, int32 Index,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Pick from Picker, as DescribePicker made it when the menu opened: false too when what it lists at Index is gone by now */
    static bool Pick(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyPickerView& Picker, int32 Index,
        const FPropertyEditFunction& OnBeforeEdit);

    /** The row's value, a ValueType */
    template <typename ValueType>
    [[nodiscard]] static const ValueType& Read(const FPropertyRowView& Row)
    {
        return *static_cast<const ValueType*>(Row.Value);
    }

    /** Writes Edited into the row's value after OnBeforeEdit hears of it */
    template <typename ValueType>
    static void Write(const FPropertyRowView& Row, ValueType&& Edited, const FPropertyEditFunction& OnBeforeEdit)
    {
        if (OnBeforeEdit)
        {
            OnBeforeEdit(FPropertyEdit(Row.Path));
        }
        *static_cast<TRemoveCVRef<ValueType>*>(Row.Value) = Forward<ValueType>(Edited);
    }

    /** A rotation row's roll, pitch and yaw in degrees, as X, Y and Z */
    [[nodiscard]] static FVector GetAngles(const FPropertyRowView& Row);

    /** Writes a rotation row from roll, pitch and yaw in degrees */
    static void SetAngles(const FPropertyRowView& Row, const FVector& Angles, const FPropertyEditFunction& OnBeforeEdit);

    /** Sets the row's value back to its default, or to the prefab's, after OnBeforeEdit hears of it */
    static bool Reset(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Adds a default element at the end of a list row's list, after OnBeforeEdit */
    static bool AppendElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Adds an element of the type at Index of DescribeTypes at the end of a list row's list; false for no such type */
    static bool AppendType(const FPropertyRowView& Row, int32 Index, const FPropertyEditFunction& OnBeforeEdit);

    /** Adds a copy of an element row's element after it */
    static bool DuplicateElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** True when Text is a value of any type that the list of an element row can hold */
    [[nodiscard]] static bool CanPasteElement(const FPropertyRowView& Row, FStringView Text);

    /** Adds the value that Text holds after an element row's element; false when the list cannot hold it */
    static bool PasteElement(const FPropertyRowView& Row, FStringView Text, const FPropertyEditFunction& OnBeforeEdit);

    /** Removes an element row's element from its list */
    static bool RemoveElement(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Moves an element row's element to index To of its list, after OnBeforeEdit */
    static bool MoveElement(const FPropertyRowView& Row, int32 To, const FPropertyEditFunction& OnBeforeEdit);
};
