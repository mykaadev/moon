#include "Content/Library/FMoonMinerContents.h"


#include "Application/MApplication.h"
#include "Assets/MAssetManager.h"
#include "Audio/MSound.h"
#include "Rendering/MFont.h"
#include "Rendering/MTexture.h"

// Loads the entries of the startup data and collects every problem, so one run of the
// game reports all of them
class FMoonMinerContentLoader final
{
public: // Functions
    /** Constructor */
    FMoonMinerContentLoader(MAssetManager& InAssets, const MDataAsset& InData)
        : Assets(InAssets), Data(InData)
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

    /** The startup data */
    const MDataAsset& Data;

    /** Every problem so far */
    TArray<FString> Problems;
};

TResult<FMoonMinerContent> FMoonMinerContents::Load(MApplication& Application)
{
    const MDataAsset* const Data = Application.GetStartupData();
    if (Data == nullptr)
    {
        return MakeError("The project has no StartupData. Set StartupData in MoonMiner.project to the id of Content/GameData.toml.");
    }

    FMoonMinerContentLoader Loader(Application.GetAssets(), *Data);
    FMoonMinerContent Content;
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
