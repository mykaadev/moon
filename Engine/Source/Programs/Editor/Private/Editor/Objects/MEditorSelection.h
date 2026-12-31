#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// What is selected in the editor, in the order it was picked: entities, or a folder of the Outliner
class MEditorSelection final
{
public: // Functions
    /** Nothing is selected. OnSelected runs each time something else is, and not for nothing */
    explicit MEditorSelection(TFunction<void()> InOnSelected);

    /** The primary entity, the one picked last, or an invalid handle when none is selected */
    [[nodiscard]] FEntity GetPrimary() const;

    /** Every selected entity that still exists, the primary one last */
    [[nodiscard]] TArray<FEntity> GetEntities() const;

    /** The selected Outliner folder, or empty */
    [[nodiscard]] const FString& GetFolder() const { return Folder; }

    /** True when Entity is one of the selected entities */
    [[nodiscard]] bool Contains(FEntity Entity) const { return Entity.IsValid() && Lookup.Contains(Entity); }

    /** Entity, or for a generated entity the nearest parent that is not generated */
    [[nodiscard]] static FEntity GetSelectable(FEntity Entity);

    /** Selects Entity alone, or nothing when invalid; a generated entity selects its real parent */
    void Select(FEntity Entity);

    /** Adds Entity as the primary one, or takes it out; for Ctrl-click */
    void Toggle(FEntity Entity);

    /** Selects Many, the last one primary; for Shift and a click over a range */
    void SelectMany(TArrayView<const FEntity> Many);

    /** Selects the Outliner folder Name instead of an entity */
    void SelectFolder(FStringView Name) { Set({}, Name); }

    /** Selects Many as they are, the last one primary, or the folder InFolder */
    void Set(TArray<FEntity> Many, FStringView InFolder);

    /** Selects no entity, and keeps the folder */
    void ClearEntities() { Set({}, FString(Folder)); }

    /** Selects what was selected before in World, or with bForward what was after; false when there is nothing */
    bool Step(bool bForward, const class MWorld& World);

    /** True when Step has a selection to go to */
    [[nodiscard]] bool CanStep(bool bForward) const { return !(bForward ? After : Before).IsEmpty(); }

    /** A number that grows each time the selection changes, so a panel can follow it by comparing */
    [[nodiscard]] uint64 GetSerial() const { return Serial; }

private: // Variables
    /** Runs when something else is selected */
    TFunction<void()> OnSelected;

    /** The selected entities, the primary one last */
    TArray<FEntity> Entities;

    /** The same entities, to ask fast whether one is selected */
    TSet<FEntity> Lookup;

    /** The selected Outliner folder */
    FString Folder;

    /** How many times the selection changed */
    uint64 Serial = 0;

    /** The earlier selections, the latest last */
    TArray<TArray<FEntity>> Before;

    /** The selections that were stepped back from, the next one last */
    TArray<TArray<FEntity>> After;
};
