#pragma once

#include "Core/CoreMinimal.h"

// The items of a View menu: UI density and scale; the choice is saved in user settings
class WViewMenuWidget final
{
public: // Functions
    WViewMenuWidget() = delete;

    /** Draws the items, inside a menu */
    static void DrawItems(class MApplication& Application);
};
