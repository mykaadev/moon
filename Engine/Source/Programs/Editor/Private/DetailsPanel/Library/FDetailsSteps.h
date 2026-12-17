#pragma once

#include "CoreMinimal.h"
#include "DetailsPanel/Library/FDetails.h"

// The steps that the Details source files share
class FDetailsSteps final
{
public: // Functions
    FDetailsSteps() = delete;

    /** The least a number must change by to count as changed */
    static constexpr float NumberTolerance = 1.0e-3f;

    /** The part names of the mesh Mesh, read in the background; unset while reading */
    [[nodiscard]] static TOptional<TArray<FString>> GetMeshParts(class MAssetLoader& Loader, const FAssetId& Mesh);

    /** Opens a transaction for an edit of Entity, unless one is open or the game plays */
    static void BeginEdit(FDetailsData& Data, class MEditor& Editor, MEntity Entity, FStringView Title);

    /** Takes the edit back, for every entity it changed, and leaves no undo step */
    static void CancelEdit(FDetailsData& Data, class MEditor& Editor);

    /** Closes the edit's transaction, with the commands that make the same change */
    static void EndEdit(FDetailsData& Data, class MEditor& Editor);

    /** The commands that redo the changes of Ended on every entity it edited */
    [[nodiscard]] static TArray<FString> GetChangeCommands(class MEditor& Editor, const FDetailsEdit& Ended);

    /** Adds or removes a component: at once in play, through an undoable command in edit */
    static void AddOrRemove(class MEditor& Editor, MEntity Entity, FStringView Name, bool bAdd);

    /** The components of Entity as blocks, with the property grid's context and the edit hooks */
    [[nodiscard]] static FDetailsComponentsView BuildComponents(
        FDetailsData& Data, class MEditor& Editor, MEntity Entity, bool bRemovable, bool bFiltered);

    /** Gives Block the property menu on a right-clicked label, and a transaction per change */
    static void AddEditHooks(FDetailsData& Data, class MEditor& Editor, MEntity Entity,
        const struct FComponentPart& Part, FDetailsComponentView& Block);

    /** True when every entity in Selected has the component Struct */
    [[nodiscard]] static bool HaveAll(
        const TArray<MEntity>& Selected, const TArray<struct FComponentType>& Types, const FStructInfo* Struct);

    /** True when the selected entities hold different values at the property Path */
    [[nodiscard]] static bool IsMixed(const FDetailsData& Data, class MEditor& Editor, const FString& Path);

    /** Remembers the value at Path of Entity before the grid writes it, once a frame */
    static void KeepBefore(FDetailsData& Data, class MEditor& Editor, MEntity Entity, const FString& Path, bool bReset);

    /** The numbers of Target's value as the grid shows them; empty for other values */
    [[nodiscard]] static TArray<float> GetNumbers(const struct FPropertyTarget& Target);

    /** Writes numbers that GetNumbers gave back into Target's value */
    static void SetNumbers(const struct FPropertyTarget& Target, const TArray<float>& Numbers);

    /** Gives To what Change changed in From: the whole value, or only the differing numbers */
    static void CopyChange(const FDetailsChangedValue& Change, const struct FPropertyTarget& From, const struct FPropertyTarget& To);

    /** The property menu's Reset to Default for Target at Path of the entity Reference */
    [[nodiscard]] static FMenuItem GetResetItem(
        class MEditor& Editor, const struct FPropertyTarget& Target, const FString& Path, const FString& Reference);

    /** Adds Reset, Copy, Paste Values and, for a behavior, Move Up and Move Down */
    static void AddComponentItems(TArray<FMenuItem>& Items, class MEditor& Editor, MEntity Entity, const struct FDetailsComponentView& Block);

    /** The property menu's Copy and Paste, for the property at Path of the entity Reference */
    static void AddValueItems(TArray<FMenuItem>& Items, class MEditor& Editor, const struct FPropertyInfo& Property,
        const FString& Path, const FString& Reference);

    /** The property menu's Revert to the instance's prefab; unset on an entity of no instance */
    [[nodiscard]] static TOptional<FMenuItem> GetPrefabItem(const FDetailsData& Data, class MEditor& Editor,
        const struct FPropertyTarget& Target, const FString& Reference);

    /** The entity the property menu is about, its property, and the prefab's value of it */
    [[nodiscard]] static TResult<FPropertyTarget> FindContext(const FDetailsData& Data, class MEditor& Editor);
};
