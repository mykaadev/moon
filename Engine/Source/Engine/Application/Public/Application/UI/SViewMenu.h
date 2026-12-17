#pragma once

#include "CoreMinimal.h"

// The items of a View menu: UI density and scale; the choice is saved in user settings
class SViewMenu final
{
public: // Functions
    SViewMenu() = delete;

    /** Draws the items, inside a menu */
    static void DrawItems(class MApplication& Application);
};
