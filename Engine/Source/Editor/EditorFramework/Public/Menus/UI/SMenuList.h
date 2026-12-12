#pragma once

#include "CoreMinimal.h"
#include "Menus/Data/FMenuItem.h"
#include "Menus/Library/FMenus.h"

// Draws a menu's items inside an open menu or popup, and reports what was chosen or typed
class SMenuList final
{
public: // Functions
    SMenuList() = delete;

    /** Draws Items; the item chosen in this frame, or the field typed in, or nothing */
    [[nodiscard]] static FMenuChoice Draw(TArrayView<const FMenuItem> Items);

    /** Draws Items, hands the item chosen in this frame to Run, and shows what Run answers as a notice */
    static void DrawAndRun(TArrayView<const FMenuItem> Items, const TFunction<FRunResult(const FMenuItem&, const FMenuChoice&)>& Run);

    /** Draws the items that modules add to the menu with the extension point Menu, given its Subject, and runs the one chosen */
    static void DrawExtensions(class MEditorContext& Editor, FStringView Menu, const MCommandArguments& Subject);

    /** Shows Result as a notice of its type; nothing when its message is empty */
    static void Notify(const FRunResult& Result);

private:
    /** Draws a command, lines or action item in its tone, with its tooltip; true when chosen */
    [[nodiscard]] static bool DrawChoosable(const FMenuItem& Item);

    /** Draws a field item, the Index-th of its menu; the text when typed in this frame */
    [[nodiscard]] static TOptional<FString> DrawField(const FMenuItem& Item, int32 Index);
};
