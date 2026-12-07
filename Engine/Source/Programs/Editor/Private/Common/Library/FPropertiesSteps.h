#pragma once

#include "Assets/AssetsTypes.h"
#include "Common/CommonTypes.h"
#include "CoreMinimal.h"
#include "Reflection/Data/FReflectionInfo.h"
#include "World/MEntity.h"

// The steps that the property rows' source files share
class FPropertiesSteps final
{
public: // Functions
    FPropertiesSteps() = delete;

    /** True when Property of Object is at its default, or equals Base's */
    [[nodiscard]] static bool IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base);

    /** True when Property shows with Context's search and filter; a struct whose name matches shows all of its properties */
    [[nodiscard]] static bool IsShown(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object,
        const FPropertyGridContext& Context);

    /** The entities an entity reference can pick: the world's authored ones that have the behavior it needs, if it needs one */
    [[nodiscard]] static TArray<MEntity> GetEntityChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context);

    /**
     * The parts a string that names a mesh part can pick: those of the mesh its sibling asset id holds. Unset while the
     * mesh is being read
     */
    [[nodiscard]] static TOptional<TArray<FString>> GetPartChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** A read-only value as text: an enum by its value's name, an entity by its name, anything else as it is saved */
    [[nodiscard]] static FString DescribeReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context);

    /**
     * True when Property's edit condition shows it: its sibling holds one of its values, or the entities edited
     * together differ in the sibling
     */
    [[nodiscard]] static bool IsConditionShown(const FStructInfo& Struct, const FPropertyInfo& Property,
        const void* Object, FStringView PathPrefix, const FPropertyGridContext& Context);

    /** The context of a struct's inner rows: no hidden property, the search unless the struct's name matches it, and the base's struct */
    [[nodiscard]] static FPropertyGridContext MakeInnerContext(const FPropertyInfo& Property, const FPropertyGridContext& Context);

    /** The asset kind an asset field takes; unset when it takes any */
    [[nodiscard]] static TOptional<EAssetType> GetAssetKind(const FPropertyInfo& Property);

    /** Tells OnBeforeEdit about Edit, when it is set */
    static void NotifyBeforeEdit(const FPropertyEditFunction& OnBeforeEdit, const FPropertyEdit& Edit);

    /** Adds the rows of the element of List at Index in ListValue, Depth levels in: its field, or a struct's name then its properties */
    static void AddElementRows(TArray<FPropertyRowView>& Rows, FStringView ListId, FStringView ListPath,
        const FListInfo& List, void* ListValue, int32 Index, const FPropertyGridContext& Context, int32 Depth);

    /** Adds a struct property's row with its type's name, then its properties one level in */
    static void AddStructRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth);

    /** Adds a list property's row with its count, then its elements one level in */
    static void AddListRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth);

    /** Adds a value's row: read-only, the same for every entity edited together, or not */
    static void AddValueRow(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context);

    /** Adds the rows of Property in Object: a struct, a list unless the entities edited together differ in it, or a value */
    static void AddPropertyRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
        const FStructInfo& Struct, const FPropertyInfo& Property, void* Object, const FPropertyGridContext& Context,
        int32 Depth);

    /** Adds the rows of Struct's properties in Object, Depth levels in, under PathPrefix */
    static void AddRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
        const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth);

    /** An enum picker: the value's name, and a menu of the enum's values */
    static void DescribeEnumPicker(FPropertyPickerView& View, const FPropertyRowView& Row);

    /**
     * An asset picker: the file name, and a menu of the project's assets of the field's kind, pictured when the grid
     * can draw them; an id no asset has is missing
     */
    static void DescribeAssetPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** A mesh part picker: the part's name, or Body for none, and a menu of the mesh's parts; a name the mesh has no part for is missing */
    static void DescribePartPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** An entity picker: the entity's name, and a menu of the world's authored entities */
    static void DescribeEntityPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** The assets a property's picker offers, by file name, in its menu's order after None */
    [[nodiscard]] static TArray<FAssetEntry> GetAssetChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context);
};
