# Assets

An asset is a file in your project's `Content` folder that the game uses: a picture, a sound, a scene, a prefab. Each asset has a `.meta` file beside it with a lasting **asset id**, and everything refers to assets by that id, never by path. So you can rename and move files without breaking what uses them.

```
Content/Sprites/
├─ Ship.png
└─ Ship.png.meta      [Asset]  Id = "4561e99d-…"  Type = "Texture"
```

## Kinds of asset

| Kind | File | Used by |
| --- | --- | --- |
| Texture | `.png` | sprites, game UI images |
| Flipbook | `.flipbook` | sprite animation ([Rendering](Rendering.md)) |
| Sound | `.wav`, `.ogg` | [Audio](Audio.md) |
| Font | `.ttf` | game UI styles |
| Input Actions | `.input` | [Input](Input.md) |
| Widget, Style | `.widget`, `.style` | [Game UI](GameUI.md) |
| Scene, Prefab | `.scene`, `.prefab` | [Scenes and prefabs](ScenesAndPrefabs.md) |
| Data | `.toml` | your own values, such as the [game settings](#game-settings) |

## Adding and changing assets

Copy a file into `Content`, or use **Import…** in the Content Browser. The editor gives every new file its `.meta` file when it opens and while it runs; the Launcher does it too when it opens a project. Rename, move, duplicate and delete assets in the Content Browser, so their `.meta` files go with them and their ids stay.

Double-click in the Content Browser opens what you'd expect: a texture or flipbook is placed in the scene as a sprite, a prefab opens in a tab, a scene opens, a sound plays. Drag a texture, flipbook or prefab into the viewport to place it under the mouse. **Show References** lists what uses an asset, and **Delete** asks first when something would break.

When a file changes on disk while the editor or a Debug or Development game runs, they follow:

| What changed | What happens |
| --- | --- |
| a texture | it loads again, and every sprite shows the new picture at once |
| a sound | the next time it plays, it is the new one |
| a prefab or scene | prefabs are read again, and the open scene's instances follow |
| a widget or style | the screen reads its files again |

## Referring to an asset

In a component, behavior or settings struct, an asset reference is a property that Details shows as a picker:

```cpp
/** The arrow that points home */
MPROPERTY(EditAnywhere)
TAssetRef<MTexture> Arrow{};

/** The HUD over a run */
MPROPERTY(EditAnywhere, AssetType("Widget"))
FAssetId HudScreen{};
```

`TAssetRef<MTexture>` and `TAssetRef<MSound>` know their kind from the class. For other kinds, use an `FAssetId` with `AssetType("...")`, which names the kind as `.meta` files do. Either way the picker offers only assets of that kind, and the file saves the id.

## Loading

The application's asset manager loads by id, and checks the kind:

```cpp
MAssetManager& Assets = Application.GetAssets();
TResult<TSharedPtr<MTexture>> Arrow = Assets.LoadTexture(View.Arrow.Id);
if (Arrow.IsError()) { FLog::Error(LogGame, "{}", Arrow.GetError().Message); }
```

Each texture and sound loads once and is shared while something holds it. Most of the time you don't load anything yourself: sprites, flipbooks, sound cues and widget screens load what they name.

| Call | Gives |
| --- | --- |
| `LoadTexture(Id)`, `LoadSound(Id)` | the texture or sound |
| `LoadInputActions(Id)` | the contexts and actions of an `.input` file |
| `GetRegistry().GetEntries()` | every asset, sorted by path, for tools |

## Game settings

A game's own settings, such as the prefabs it places and its tuning, are a reflected struct in a data file that the project names:

```cpp
struct MSTRUCT(DisplayName("Ship Game Settings")) FShipGameSettings final
{
    MPROPERTY(EditAnywhere, AssetType("Prefab"))
    FAssetId Ship{};

    MPROPERTY(EditAnywhere, Units("cm/s"))
    float TopSpeed = 900.0f;
};

Types.RegisterStruct<FShipGameSettings>();                                                        // in RegisterComponents
const TResult<FShipGameSettings> Settings = Application.ReadGameSettings<FShipGameSettings>();   // in OnStart
```

```toml
# Content/Settings/Ship.toml, named as GameSettings in Ship.project
[ShipGameSettings]
Ship = "73e5724b-5d18-4e20-877f-1f3a3f102a64"
TopSpeed = 1200.0
```

The file has one table, named after the struct without its `F`. **Project Settings → Maps & Startup** picks the file and edits its values; with none picked, a **Create** button writes one. `ReadGameSettings` reads the file at each call, so Play in the editor sees the last save. It fails when the project names no file or the file holds another struct's table, and warns about keys the struct does not have.

## When something is wrong

The game does not start when two `.meta` files share an id, a `.meta` file cannot be read, or a `.meta` file has no file beside it. The error lists every problem at once, each with the file to fix.

## Next

[Guide 3](../Guides/03-AddingContent.md) adds a picture and a sound and uses them in a scene.
