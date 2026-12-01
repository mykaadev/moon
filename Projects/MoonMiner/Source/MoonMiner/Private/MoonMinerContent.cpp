#include "MoonMinerContent.h"

#include "World/Prefab.h"

#include "Application/Application.h"
#include "Assets/AssetManager.h"
#include "Audio/Sound.h"
#include "Rendering/Font.h"
#include "Rendering/Texture.h"

// Loads the entries of the startup data and collects every problem, so one run of the
// game reports all of them
class FMoonMinerContentLoader final
{
public: // Functions
    /** Constructor */
    FMoonMinerContentLoader(MAssetManager& InAssets, MPrefabLibrary& InPrefabs, const FDataAsset& InData)
        : Assets(InAssets), Prefabs(InPrefabs), Data(InData)
    {
    }

    /** The texture that the data names at Key, or empty after adding the problem */
    [[nodiscard]] TSharedPtr<MTexture> LoadTexture(FStringView Key)
    {
        const TResult<FAssetId> Id = Data.GetAssetId(Key);
        if (Id.IsError())
        {
            Problems.Add(Id.GetError().Message);
            return nullptr;
        }
        TResult<TSharedPtr<MTexture>> Texture = Assets.LoadTexture(Id.GetValue());
        if (Texture.IsError())
        {
            Problems.Add(FString::Format("{}: {}", Key, Texture.GetError().Message));
            return nullptr;
        }
        return Texture.StealValue();
    }

    /** The id of the texture that the data names at Key, checked by loading it once, or an invalid id after adding the problem */
    [[nodiscard]] FAssetId FindSprite(FStringView Key)
    {
        const TSharedPtr<MTexture> Texture = LoadTexture(Key);
        return Texture.IsValid() ? Data.GetAssetId(Key).GetValue() : FAssetId();
    }

    /** The id of the prefab that the data names at Key, checked by reading it once, or an invalid id after adding the problem */
    [[nodiscard]] FAssetId FindPrefab(FStringView Key)
    {
        const TResult<FAssetId> Id = Data.GetAssetId(Key);
        if (Id.IsError())
        {
            Problems.Add(Id.GetError().Message);
            return FAssetId();
        }
        if (const TOptional<FString> Problem = Prefabs.GetProblem(Id.GetValue()); Problem.IsSet())
        {
            Problems.Add(FString::Format("{}: {}", Key, Problem.GetValue()));
            return FAssetId();
        }
        return Id.GetValue();
    }

    /** The sound that the data names at Key, or empty after adding the problem */
    [[nodiscard]] TSharedPtr<MSound> LoadSound(FStringView Key)
    {
        const TResult<FAssetId> Id = Data.GetAssetId(Key);
        if (Id.IsError())
        {
            Problems.Add(Id.GetError().Message);
            return nullptr;
        }
        TResult<TSharedPtr<MSound>> Sound = Assets.LoadSound(Id.GetValue());
        if (Sound.IsError())
        {
            Problems.Add(FString::Format("{}: {}", Key, Sound.GetError().Message));
            return nullptr;
        }
        return Sound.StealValue();
    }

    /** The font that the data names at Key, at PixelHeight, or empty after adding the problem */
    [[nodiscard]] TSharedPtr<MFont> LoadFont(FStringView Key, float PixelHeight)
    {
        const TResult<FAssetId> Id = Data.GetAssetId(Key);
        if (Id.IsError())
        {
            Problems.Add(Id.GetError().Message);
            return nullptr;
        }
        TResult<TSharedPtr<MFont>> Font = Assets.LoadFont(Id.GetValue(), PixelHeight);
        if (Font.IsError())
        {
            Problems.Add(FString::Format("{}: {}", Key, Font.GetError().Message));
            return nullptr;
        }
        return Font.StealValue();
    }

    /** Every problem so far */
    [[nodiscard]] const TArray<FString>& GetProblems() const { return Problems; }

private: // Variables
    /** Loads the assets */
    MAssetManager& Assets;

    /** Reads the prefabs */
    MPrefabLibrary& Prefabs;

    /** The startup data */
    const FDataAsset& Data;

    /** Every problem so far */
    TArray<FString> Problems;
};

TResult<FMoonMinerContent> FMoonMinerContent::Load(MApplication& Application)
{
    const FDataAsset* const Data = Application.GetStartupData();
    if (Data == nullptr)
    {
        return MakeError("The project has no StartupData. Set StartupData in MoonMiner.project to the id of Content/GameData.toml.");
    }

    FMoonMinerContentLoader Loader(Application.GetAssets(), Application.GetPrefabs(), *Data);
    FMoonMinerContent Content;
    Content.Ship = Loader.FindSprite("Sprites.Ship");
    Content.Flame = Loader.FindSprite("Sprites.Flame");
    Content.RockSmall = Loader.FindSprite("Sprites.RockSmall");
    Content.RockMedium = Loader.FindSprite("Sprites.RockMedium");
    Content.RockLarge = Loader.FindSprite("Sprites.RockLarge");
    Content.Ore = Loader.FindSprite("Sprites.Ore");
    Content.Debris = Loader.FindSprite("Sprites.Debris");
    Content.Base = Loader.FindSprite("Sprites.Base");
    Content.CrystalPrefab = Loader.FindPrefab("Prefabs.Crystal");
    Content.FlamePrefab = Loader.FindPrefab("Prefabs.Flame");
    Content.Arrow = Loader.LoadTexture("Sprites.Arrow");
    Content.SmallFont = Loader.LoadFont("Fonts.Hud", 16.0f);
    Content.HudFont = Loader.LoadFont("Fonts.Hud", 22.0f);
    Content.TitleFont = Loader.LoadFont("Fonts.Hud", 64.0f);
    Content.ThrustSound = Loader.LoadSound("Sounds.Thrust");
    Content.LaserSound = Loader.LoadSound("Sounds.Laser");
    Content.OreSound = Loader.LoadSound("Sounds.Ore");
    Content.BankSound = Loader.LoadSound("Sounds.Bank");
    Content.HitSound = Loader.LoadSound("Sounds.Hit");
    Content.BumpSound = Loader.LoadSound("Sounds.Bump");
    Content.StartSound = Loader.LoadSound("Sounds.Start");
    Content.OverSound = Loader.LoadSound("Sounds.Over");

    if (!Loader.GetProblems().IsEmpty())
    {
        return MakeError("Cannot load the content of Moon Miner:\n{}", FString::Join(Loader.GetProblems(), "\n"));
    }
    return Content;
}

FAssetId FMoonMinerContent::GetRockSprite(ERockSize Size) const
{
    switch (Size)
    {
    case ERockSize::Small:  return RockSmall;
    case ERockSize::Medium: return RockMedium;
    case ERockSize::Large:  return RockLarge;
    }
    return RockSmall;
}
