#pragma once

#include "AssetId.h"
#include "CoreMinimal.h"
#include "MiningRun.h"

// The art and sound of Moon Miner. The startup data of the project names each piece by asset
// id, under [Sprites], [Prefabs], [Sounds] and [Fonts]. The world's sprites are asset ids, which
// the engine draws; the HUD's arrow, the fonts and the sounds are loaded here, for the game
struct FMoonMinerContent final
{
public: // Functions
    /** Checks every texture and prefab, and loads every font and sound that the startup data names. Fails with every missing or wrong entry at once */
    [[nodiscard]] static TResult<FMoonMinerContent> Load(class MApplication& Application);

    /** The sprite of a rock of Size */
    [[nodiscard]] FAssetId GetRockSprite(ERockSize Size) const;

public: // Variables
    /** The player's ship, pointing right */
    FAssetId Ship;

    /** The engine flame, pointing left */
    FAssetId Flame;

    /** A small rock */
    FAssetId RockSmall;

    /** A medium rock */
    FAssetId RockMedium;

    /** A large rock */
    FAssetId RockLarge;

    /** An ore crystal */
    FAssetId Ore;

    /** A debris piece */
    FAssetId Debris;

    /** The base station */
    FAssetId Base;

    /** The prefab of a rock's ore crystal, placed under each rock */
    FAssetId CrystalPrefab;

    /** The prefab of the engine flame, placed under the ship */
    FAssetId FlamePrefab;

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
