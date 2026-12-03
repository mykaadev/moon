#pragma once

#include "CoreMinimal.h"

// The HUD's arrow and fonts, and the sounds of a run starting and ending, loaded from the assets that the game's view names
struct FMoonMinerContent final
{
public: // Variables
    /** The HUD arrow, pointing right */
    TSharedPtr<class MTexture> Arrow;

    /** Small HUD text */
    TSharedPtr<class MFont> SmallFont;

    /** HUD text */
    TSharedPtr<class MFont> HudFont;

    /** Large titles */
    TSharedPtr<class MFont> TitleFont;

    /** A run starting */
    TSharedPtr<class MSound> StartSound;

    /** A run ending */
    TSharedPtr<class MSound> OverSound;
};
