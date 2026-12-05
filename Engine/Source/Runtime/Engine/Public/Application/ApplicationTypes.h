#pragma once

#include "CoreMinimal.h"

/** A function that registers the game's components, so tools and scenes know them */
using FRegisterComponentsFunction = void (*)(class MComponentRegistry& Types);

// How Debug and Development builds show the developer tools: the panels (Stats, Output Log,
// Insights, Console Variables, Input) and the console
enum class EDeveloperTools : uint8
{
    None,    // no developer tools, as in the Launcher, whose whole window is UI
    Overlay, // a menu bar and the panels over the game, shown and hidden with the developer key
    Docked,  // the panels only, always shown, for a client that draws its own menu bar, such as the editor
};
