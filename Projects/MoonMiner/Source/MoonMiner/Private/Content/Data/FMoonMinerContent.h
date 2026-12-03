#pragma once

#include "CoreMinimal.h"

// The HUD's art, the fonts and the sounds of Moon Miner, which the project's startup data names by asset id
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

    /** The engine's rumble, a loop */
    TSharedPtr<class MSound> ThrustSound;

    /** The mining laser's hum, a loop */
    TSharedPtr<class MSound> LaserSound;

    /** One ore mined */
    TSharedPtr<class MSound> OreSound;

    /** Ore banked at the base */
    TSharedPtr<class MSound> BankSound;

    /** Debris hitting the ship */
    TSharedPtr<class MSound> HitSound;

    /** The ship bumping into a rock or a wall */
    TSharedPtr<class MSound> BumpSound;

    /** A run starting */
    TSharedPtr<class MSound> StartSound;

    /** A run ending */
    TSharedPtr<class MSound> OverSound;
};
