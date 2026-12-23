#pragma once

#include "CoreMinimal.h"
#include "DetailsPanel/Library/FDetails.h"

// The steps that the Details source files share
class FDetailsSteps final
{
public: // Functions
    FDetailsSteps() = delete;

    /** Adds or removes a component: at once in play, through an undoable command in edit */
    static void AddOrRemove(class MEditor& Editor, MEntity Entity, FStringView Name, bool bAdd);

    /** The components of Entity as blocks, with the property grid's context and the edit hooks */
    [[nodiscard]] static FDetailsComponentsView BuildComponents(
        FDetailsData& Data, class MEditor& Editor, MEntity Entity, bool bHasMenu, bool bFiltered);

    /** Gives Block the property menu on a right-clicked label, and a transaction per change */
    static void AddEditHooks(FDetailsData& Data, class MEditor& Editor, MEntity Entity,
        const struct FComponentPart& Part, FDetailsComponentView& Block);

    /** True when every entity in Selected has the component Struct */
    [[nodiscard]] static bool HaveAll(
        const TArray<MEntity>& Selected, const TArray<struct FComponentType>& Types, const FStructInfo* Struct);

    /** The component of Struct of each other entity edited together, which all have one; for a behavior that named Key, where there is one */
    [[nodiscard]] static TArray<const void*> FindOthers(
        const FDetailsData& Data, const class MComponentRegistry& Types, const FStructInfo& Struct, FStringView Key);

    /** Remembers the value at Path of Entity before the grid makes Edit there, once a frame */
    static void KeepBefore(FDetailsData& Data, class MEditor& Editor, MEntity Entity, const FString& Path, const struct FPropertyEdit& Edit);

    /** The entities the property menu is about: the selected ones that have the property, or the one it was opened for */
    [[nodiscard]] static TArray<MEntity> GetContextEntities(const FDetailsData& Data, class MEditor& Editor);

    /** An item of the property menu that runs the command Id with Arguments for each of its entities */
    [[nodiscard]] static FMenuItem MakeValueItem(const FDetailsData& Data, class MEditor& Editor, FStringView Id,
        const class MCommandArguments& Arguments, FStringView Label);

    /** Runs the command of Item for each entity of the property menu, as one undo step */
    static void RunForEach(const FDetailsData& Data, class MEditor& Editor, const FMenuItem& Item);

    /** The property menu's Reset to Default for Target of the entity Reference */
    [[nodiscard]] static FMenuItem GetResetItem(
        const FDetailsData& Data, class MEditor& Editor, const struct FPropertyTarget& Target, const FString& Reference);

    /** Adds Reset, Copy, Paste Values and, for a behavior, Move Up and Move Down */
    static void AddComponentItems(TArray<FMenuItem>& Items, class MEditor& Editor, MEntity Entity, const struct FDetailsComponentView& Block);

    /** The property menu's Copy and Paste, for Property of the entity Reference */
    static void AddValueItems(TArray<FMenuItem>& Items, const FDetailsData& Data, class MEditor& Editor,
        const struct FPropertyInfo& Property, const FString& Reference);

    /** The property menu's Revert to the instance's prefab; unset on an entity of no instance, and for several entities */
    [[nodiscard]] static TOptional<FMenuItem> GetPrefabItem(const FDetailsData& Data, class MEditor& Editor,
        const struct FPropertyTarget& Target, const FString& Reference);

    /** The entity the property menu is about, its property, and the prefab's value of it */
    [[nodiscard]] static TResult<FPropertyTarget> FindContext(const FDetailsData& Data, class MEditor& Editor);
};
