#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"
#include "World/Types/FEntity.h"

// The commands that select entities, and that hide and lock them in the editor only
class LSelectionCommandsLibrary final
{
public: // Functions
    LSelectionCommandsLibrary() = delete;

    /** Registers the commands in Commands */
    static void Register(class MEditor& Editor, class MCommandRegistry& Commands);

    /** Adds the Select submenu of the Edit menu */
    static void AddSelectMenu(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** Adds what every entity menu offers: Select Same, Group and Visibility, for the selection */
    static void AddEntityItems(TArray<FMenuItem>& Items, class MEditor& Editor);

    /** Adds the Visibility submenu: Hide, Isolate, Show All and Lock, for the selection */
    static void AddVisibilityMenu(TArray<FMenuItem>& Items, class MEditor& Editor);

private:
    /** Every entity that a person made and can select, in the shown world */
    [[nodiscard]] static TArray<FEntity> GetAll(class MEditor& Editor);

    /** Adds a command that needs no input to Commands; with bNeedsSelection it needs a selected entity */
    static void Add(class MEditor& Editor, class MCommandRegistry& Commands, FStringView Id, FStringView Title, FStringView Description,
        FStringView Shortcut, bool bNeedsSelection, TFunction<FString()> Run);

    /** Registers the commands that change the selection */
    static void RegisterSelecting(class MEditor& Editor, class MCommandRegistry& Commands);

    /** Registers the commands that hide and lock */
    static void RegisterVisibility(class MEditor& Editor, class MCommandRegistry& Commands);

    /** Selects the entities that Arguments name, for entity.select */
    [[nodiscard]] static TResult<struct FCommandResult> SelectNamed(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** select.same: every entity with the type or the asset of the selected one */
    [[nodiscard]] static TResult<struct FCommandResult> SelectSame(class MEditor& Editor, const class FCommandArguments& Arguments);

    /** Hides every entity that is not selected, over a selected one, or under one */
    static void Isolate(class MEditor& Editor);

    /** Hides the selected entities, or shows them when all are hidden */
    static FString ToggleHidden(class MEditor& Editor);

    /** Locks the selected entities, or unlocks them when all are locked */
    static FString ToggleLocked(class MEditor& Editor);
};
