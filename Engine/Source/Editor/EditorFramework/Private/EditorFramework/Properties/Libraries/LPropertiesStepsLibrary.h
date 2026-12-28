#pragma once

#include "Assets/Types/AssetsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FReflectionInfo.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "World/Types/FEntity.h"

// The steps that the property rows' source files share
class LPropertiesStepsLibrary final
{
public: // Functions
    LPropertiesStepsLibrary() = delete;

    /** True when Property of Object is at its default, or equals Base's */
    [[nodiscard]] static bool IsUnchanged(const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const void* Base);

    /** True when Property shows with Context's search */
    [[nodiscard]] static bool IsShown(
        const FStructInfo& Struct, const FPropertyInfo& Property, const void* Object, const FPropertyGridContext& Context);

    /** The entities a reference can pick: those with the behavior it needs, if any */
    [[nodiscard]] static TArray<FEntity> GetEntityChoices(const FPropertyInfo& Property, const FPropertyGridContext& Context);

    /** The texts that a string picks from, when the context has some for it; unset otherwise */
    [[nodiscard]] static TOptional<TArray<FString>> GetTextChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** The mesh part names a string can pick; unset while the mesh is being read */
    [[nodiscard]] static TOptional<TArray<FString>> GetPartChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** A read-only value as text, such as an enum's value name */
    [[nodiscard]] static FString DescribeReadOnly(const FPropertyInfo& Property, const void* Value, const FPropertyGridContext& Context);

    /** True when Property's edit condition shows it, given its sibling's value */
    [[nodiscard]] static bool IsConditionShown(const FStructInfo& Struct, const FPropertyInfo& Property,
        const void* Object, FStringView PathPrefix, const FPropertyGridContext& Context);

    /** True when Property and all in it have their defaults, or Base's values, in every entity edited together */
    [[nodiscard]] static bool IsUntouched(const FStructInfo& Struct, const FPropertyInfo& Property,
        const void* Object, const void* Base, FStringView Path, const FPropertyGridContext& Context);

    /** Adds the row that shows or hides the advanced properties with the names in Advanced */
    static void AddMoreRow(TArray<FPropertyRowView>& Rows, FString&& MoreId, const TArray<FString>& Advanced, bool bOpened, int32 Depth);

    /** The context for the rows inside a struct property */
    [[nodiscard]] static FPropertyGridContext MakeInnerContext(const FPropertyInfo& Property, const FPropertyGridContext& Context);

    /** The asset type an asset field takes; empty when it takes any */
    [[nodiscard]] static FName GetAssetType(const FPropertyInfo& Property);

    /** Adds a column to Columns for each shown property of Struct, whose paths start with Prefix */
    static void AddColumns(TArray<FPropertyColumnView>& Columns, FStringView Prefix, const FStructInfo& Struct);

    /** The width that the field of Property needs in a table, in UI pixels */
    [[nodiscard]] static float GetColumnWidth(const FPropertyInfo& Property);

    /** Tells OnBeforeEdit about Edit, when it is set */
    static void NotifyBeforeEdit(const FPropertyEditFunction& OnBeforeEdit, const FPropertyEdit& Edit);

    /** Adds the rows of the list element at Index, Depth levels in */
    static void AddElementRows(TArray<FPropertyRowView>& Rows, FStringView ListId, FStringView ListPath,
        const FListInfo& List, void* ListValue, int32 Index, const FPropertyGridContext& Context, int32 Depth);

    /** Adds a struct property's row with its type's name, then its properties one level in */
    static void AddStructRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth);

    /** Adds a list property's row with its count, then its elements one level in */
    static void AddListRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context, int32 Depth);

    /** Adds the row of a value of any type, then the properties of its type one level in, as Inner has them */
    static void AddAnyRows(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, FPropertyGridContext Inner, int32 Depth);

    /** What a value of any type holds, in a few words, such as "Heal (Amount 25)" */
    [[nodiscard]] static FString DescribeAny(const class FAnyValue& Value, const FPropertyGridContext& Context);

    /** The types of Kind, in the order a menu offers them: by category, then by name */
    [[nodiscard]] static TArray<const struct FKindEntry*> GetTypeChoices(const class FKindInfo& Kind);

    /** Adds the types of Kind to a picker's menu */
    static void AddTypes(FPropertyPickerView& View, const class FKindInfo& Kind);

    /** Describes the picker of a type: the type's name, and a menu of the types of its kind */
    static void DescribeTypePicker(FPropertyPickerView& View, const FPropertyRowView& Row);

    /** Adds a value's row: read-only, the same for every entity edited together, or not */
    static void AddValueRow(TArray<FPropertyRowView>& Rows, FPropertyRowView&& Row, const FPropertyGridContext& Context);

    /** Adds the rows of Property in Object: a struct, a list, or a value */
    static void AddPropertyRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
        const FStructInfo& Struct, const FPropertyInfo& Property, void* Object, const FPropertyGridContext& Context,
        int32 Depth);

    /** The one property of Struct that shows, when it is a struct without a field of its own; null otherwise */
    [[nodiscard]] static const FPropertyInfo* FindOnlyStruct(const FStructInfo& Struct, const FPropertyGridContext& Context);

    /** True when a field that was registered for the type draws Property, which is a struct */
    [[nodiscard]] static bool HasOwnField(const FPropertyInfo& Property, const FPropertyGridContext& Context);

    /** Adds the rows of Struct's properties in Object, Depth levels in, under PathPrefix */
    static void AddRows(TArray<FPropertyRowView>& Rows, FStringView Id, FStringView PathPrefix,
        const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, int32 Depth);

    /** An enum picker: the value's name, and a menu of the enum's values */
    static void DescribeEnumPicker(FPropertyPickerView& View, const FPropertyRowView& Row);

    /** Describes an asset picker: its file name and a menu of assets of the field's type */
    static void DescribeAssetPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** Describes the picker of a text that is one of Choices, or empty */
    static void DescribeTextPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const TArray<FString>& Choices);

    /** Describes a mesh part picker: the part name and a menu of the mesh's parts */
    static void DescribePartPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** An entity field while its menu is closed: the entity's name, and no choices */
    [[nodiscard]] static FPropertyPickerView DescribeEntityField(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** An entity picker: the entity's name, and a menu of the world's authored entities */
    static void DescribeEntityPicker(FPropertyPickerView& View, const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** The assets of Type, or all when empty, by name */
    [[nodiscard]] static TArray<FAssetEntry> GetAssetChoices(FName Type, const FPropertyGridContext& Context);

    /** The asset whose id is Payload, when a field for assets of Type takes it, or for all when empty; unset otherwise */
    [[nodiscard]] static TOptional<FAssetId> FindDropped(const class MAssetRegistry& Assets, FName Type, FStringView Payload);

    /** What the entry of Asset shows in a menu of assets of Type, or of all when empty; without an asset, the crossed tile of None */
    [[nodiscard]] static FPropertyPickerAsset DescribeAssetEntry(const FAssetId& Asset, FName Type, const class MAssetRegistry* Assets,
        const TFunction<FAssetThumbnailView(const FAssetEntry& Entry)>& DescribeAsset);
};
