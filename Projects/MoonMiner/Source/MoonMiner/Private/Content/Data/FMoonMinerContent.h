#pragma once

#include "CoreMinimal.h"

// The HUD's arrow, and the sounds of a run starting and ending, loaded from the assets that the game's view names
struct FMoonMinerContent final
{
public: // Variables
    /** The HUD arrow, pointing right */
    TSharedPtr<class MTexture> Arrow;

    /** A run starting */
    TSharedPtr<class MSound> StartSound;

    /** A run ending */
    TSharedPtr<class MSound> OverSound;
};
