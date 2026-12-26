#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Menus/Types/FMenuItem.h"

// Draws a menu's items inside an open menu or popup, and reports what was chosen or typed
class WMenuListWidget final
{
public: // Functions
    WMenuListWidget() = delete;

    /** Draws Items; the item chosen in this frame, or the field typed in, or nothing */
    [[nodiscard]] static FMenuChoice Draw(TArrayView<const FMenuItem> Items);

    /** Draws sections of Items under a search; for a long menu that people know by name */
    [[nodiscard]] static FMenuChoice DrawSearched(TArrayView<const FMenuItem> Items, FStringView Hint);

    /** Draws Items, hands the item chosen in this frame to Run, and shows what Run answers as a notice */
    static void DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<TResult<FString>(const FMenuItem&, const FMenuChoice&)>& Run);

    /** Draws the items modules add to the menu Menu for Subject, and runs the chosen one */
    static void DrawExtensions(class IEditorContext& Editor, FStringView Menu, const FCommandArguments& Subject);

    /** Shows an action's result as a notice: text as information, an error as a warning */
    static void Notify(const TResult<FString>& Result);

private:
    /** Draws a command, lines or action item in its tone, with its tooltip; true when chosen */
    [[nodiscard]] static bool DrawChoosable(const FMenuItem& Item);

    /** Draws a field item, the Index-th of its menu; the text when typed in this frame */
    [[nodiscard]] static TOptional<FString> DrawField(const FMenuItem& Item, int32 Index);
};
