# 4. Adding Content

**Guide 4 of 18** · Previous: [3. Writing Game Code](03-WritingGameCode.md) · Next: [5. Building Tool UI](05-BuildingToolUI.md) · [All guides](../README.md#guides)

This guide adds an image and a font to a game, and draws them. It takes about five minutes. The [Assets](../Reference/Assets.md) reference explains the parts in more detail.

You need: a project with a game class, as in [guide 2](02-CreatingAProject.md) and [guide 3](03-WritingGameCode.md).

## Step 1: Put the files in `Content/`

Use any folders you like:

```text
Projects/MyGame/Content/Sprites/Ship.png
Projects/MyGame/Content/Fonts/MyFont.ttf
```

Images are PNG files. Sounds are WAV files, which [guide 18](18-PlayingSounds.md) plays. Fonts are TrueType (`.ttf`) files. When a font comes with a license file, put it next to the font. The [asset types](../Reference/Assets.md#asset-types-eassettype) table lists every kind of file the engine loads.

## Step 2: Import

Open the project in the Launcher: it [imports new content before it builds](../Reference/ProjectsAndLauncher.md#opening-a-project-step-by-step). Or import from a terminal:

```bash
Engine/Binaries/Development/Launcher -ImportContent=Projects/MyGame/MyGame.project
```

Each new file gets a [`.meta` file](../Reference/Assets.md#meta-files-fassetmeta) next to it:

```text
Content/Sprites/Ship.png.meta
    [Asset]
    Id = "4561e99d-4884-42d2-90c2-7254b49b691e"
    Type = "Texture"
```

The `Id` is the [asset id](../Reference/Assets.md#asset-ids-fassetid): the asset's name for the engine. It never changes, even when you rename or move the file. Always move the `.meta` file together with its asset.

## Step 3: Name the assets in a data file

Create `Content/GameData.toml` and copy the ids from the `.meta` files:

```toml
[Sprites]
Ship = "4561e99d-4884-42d2-90c2-7254b49b691e"

[Fonts]
Hud = "f421e16c-6008-42ce-b551-ce51e5bc106c"
```

Import again, so the data file gets its own `.meta` file. [Data files](../Reference/Assets.md#data-files-mdataasset) can also hold numbers, text and true/false values.

## Step 4: Make it the startup data

Copy the id from `Content/GameData.toml.meta` into the [project file](../Reference/ProjectsAndLauncher.md#the-project-file):

```toml
# MyGame.project
[Project]
Name = "MyGame"
StartupData = "de245228-a8db-406f-9003-0ca62022bbd8"
```

The game reads its [startup data](../Reference/Assets.md#startup-data) before the first frame.

## Step 5: Load the assets

Load once, in `OnStart`, and keep the pointers:

```cpp
void OnStart(MApplication& Application) override
{
    const MDataAsset* Data = Application.GetStartupData();
    if (Data == nullptr)
    {
        FLog::Error(LogMyGame, "The project has no StartupData.");
        Application.RequestExit(1);
        return;
    }

    const TResult<FAssetId> ShipId = Data->GetAssetId("Sprites.Ship");
    const TResult<FAssetId> FontId = Data->GetAssetId("Fonts.Hud");
    if (ShipId.IsError() || FontId.IsError())
    {
        FLog::Error(LogMyGame, "GameData.toml needs Sprites.Ship and Fonts.Hud.");
        Application.RequestExit(1);
        return;
    }

    TResult<TSharedPtr<MTexture>> Ship = Application.GetAssets().LoadTexture(ShipId.GetValue());
    TResult<TSharedPtr<MFont>> Font = Application.GetAssets().LoadFont(FontId.GetValue(), 22.0f);
    if (Ship.IsError() || Font.IsError())
    {
        FLog::Error(LogMyGame, "{}", Ship.IsError() ? Ship.GetError().Message : Font.GetError().Message);
        Application.RequestExit(1);
        return;
    }
    ShipTexture = Ship.StealValue();
    HudFont = Font.StealValue();
}
```

- `GetAssets()` is the [asset manager](../Reference/EngineModule.md#massetmanager). It loads each texture or font once and shares it.
- Each step returns a [`TResult`](../Reference/CoreTypes.md#results-tresultt), so a missing asset becomes a readable error instead of a crash.
- The textures and fonts come back as [`TSharedPtr`](../Reference/CoreTypes.md#tsharedptrt-and-tweakptrt-shared-ownership), because the asset manager and your game both hold them.
- `RequestExit(1)` [ends the game with a failure](03-WritingGameCode.md#ending-the-game), so an automated run notices a broken asset.

## Step 6: Draw

```cpp
void OnRender(MRenderer& Renderer) override
{
    // The world, in centimeters, through the camera
    FCamera2D Camera;
    Camera.Center = ShipPosition;
    Camera.PixelsPerCentimeter = Renderer.GetOutputSize().Y / 1500.0f;
    Renderer.SetCamera(Camera);
    Renderer.DrawSprite(*ShipTexture, ShipPosition, {120.0f, 120.0f}, ShipAngle);

    // The HUD, in pixels
    Renderer.DrawText(*HudFont, "ORE 12", {20.0f, 20.0f}, FColor::White());
}
```

Include `Assets/MAssetManager.h`, `Rendering/MTexture.h` and `Rendering/MFont.h`.

The world is in centimeters with Y pointing up; the HUD is in screen pixels with Y pointing down. [`MRenderer`](../Reference/EngineModule.md#mrenderer) explains the two spaces, and [`FCamera2D`](../Reference/EngineModule.md#fcamera2d) explains the zoom.

## When something goes wrong

| Message | Fix |
| --- | --- |
| `'A.png' and 'B.png' have the same asset id` | You copied a `.meta` file. Delete the copy's `.meta` file and import again |
| `'X.png.meta' describes 'X.png', which does not exist` | Move the `.meta` file with its asset, or delete it |
| `No asset has the id ...` | The id in the data file is wrong, or its `.meta` file is missing. Copy the id again |
| `The asset ... is a Font, not a Texture` | The data file names the wrong asset for that key |
| `'GameData.toml' has no text value named Sprites.Rock` | Add the key to the data file, or fix its spelling |

[The registry](../Reference/Assets.md#the-registry-massetregistry) lists every check that runs at startup.

## A complete example

[Moon Miner](../../../Projects/MoonMiner/README.md) is a whole game built this way: its sprites, its font and `Content/GameData.toml` follow these steps.

## Next

[5. Building Tool UI](05-BuildingToolUI.md): build debug panels and tool windows with the engine's UI layer.
