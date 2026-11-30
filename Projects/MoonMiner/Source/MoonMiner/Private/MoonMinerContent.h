#pragma once

#include "CoreMinimal.h"
#include "MiningRun.h"

// The textures and fonts of Moon Miner. The startup data of the project names each one by
// asset id, under [Sprites] and [Fonts]
struct FMoonMinerContent final
{
public: // Functions
    /** Loads every texture and font that the startup data names. Fails with every missing or wrong entry at once */
    [[nodiscard]] static TResult<FMoonMinerContent> Load(class MApplication& Application);

    /** The texture of a rock of Size */
    [[nodiscard]] const class MTexture& GetRockTexture(ERockSize Size) const;

public: // Variables
    /** The player's ship, pointing right */
    TSharedPtr<class MTexture> Ship;

    /** The engine flame, pointing left */
    TSharedPtr<class MTexture> Flame;

    /** A small rock */
    TSharedPtr<class MTexture> RockSmall;

    /** A medium rock */
    TSharedPtr<class MTexture> RockMedium;

    /** A large rock */
    TSharedPtr<class MTexture> RockLarge;

    /** An ore crystal */
    TSharedPtr<class MTexture> Ore;

    /** A debris piece */
    TSharedPtr<class MTexture> Debris;

    /** The base station */
    TSharedPtr<class MTexture> Base;

    /** The HUD arrow, pointing right */
    TSharedPtr<class MTexture> Arrow;

    /** Small HUD text */
    TSharedPtr<class MFont> SmallFont;

    /** HUD text */
    TSharedPtr<class MFont> HudFont;

    /** Large titles */
    TSharedPtr<class MFont> TitleFont;
};
