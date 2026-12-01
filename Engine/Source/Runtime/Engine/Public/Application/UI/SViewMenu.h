#pragma once

#include "CoreMinimal.h"

// The items of a View menu: the density of the UI (Compact, Comfortable) and its scale
// (100, 125, 150 %). A choice is saved in the user's settings
//
//     if (SUI::BeginMenu("View")) { SViewMenu::DrawItems(Application); SUI::EndMenu(); }
class SViewMenu final
{
public: // Functions
    SViewMenu() = delete;

    /** Draws the items, inside a menu */
    static void DrawItems(class MApplication& Application);
};
