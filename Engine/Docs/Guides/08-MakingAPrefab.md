# 8. Making a Prefab

**Guide 8 of 10** · Previous: [7. Making Things Collide](07-MakingThingsCollide.md) · Next: [9. Reading Input](09-ReadingInput.md)

You will turn the rock into a prefab, place copies of it, change them all at once, nest one prefab in another, and place a prefab from code.

You need: the rock from guide 7, with its body, collider and behavior.

A **prefab** is a saved entity, with its components, behaviors and children, that you place many times. Each placed copy is an **instance**: it follows the prefab, except for the values you change on it.

## 1. Make it

Right-click the rock in the Outliner and choose **Prefab → Make Prefab from This**. The rock is saved as `Content/Prefabs/Rock/Rock.prefab`, and the rock in the scene becomes its first instance.

## 2. Place instances

Drag **Rock.prefab** from the Content Browser into the view. The rock shows under the mouse while you drag, and lands where you let go. Place three.

## 3. Change one, or all

- **One**: select an instance and change a value in Details. That value now belongs to the instance. **Revert** takes the instance back to the prefab's values.
- **All, from an instance**: press **Apply**. The instance's values go into the prefab, and every instance follows, except where it changed that value itself.
- **All, in the prefab**: double-click the prefab in the Content Browser. It opens in a tab of its own; change it, and save with **Ctrl S**.

An instance saves only the values it changed ([how instances follow their prefab](../Reference/ScenesAndPrefabs.md#instances)). **Unpack** makes an instance plain entities again, which no longer follow the prefab. Press **Simulate** in a prefab's tab to watch it run, without playing the game.

## 4. Nest prefabs

A prefab can hold instances of other prefabs. Open Rock's tab and drag a prefab, such as a crystal, from the Content Browser onto the rock: it goes under the rock, where you drop it. **Create Child → From Prefab** in the Outliner's right-click menu does the same. Save: every rock now carries the crystal, and changes to the crystal prefab reach all of them.

![Moon Miner's LargeRock prefab in its tab, with a Crystal instance nested in it](../Images/Guide-Prefab.png)

Moon Miner's three rocks each nest **Crystal**, and each changes only the crystal's size.

## 5. Place one from code

Name the prefab in a setting, so it is picked in the editor and saved with the scene:

```cpp
// My Game's settings, which each scene holds once
struct MSTRUCT(DisplayName("My Game")) FMyGameSettings final
{
    /** The rock placed at the start */
    MPROPERTY(EditAnywhere, AssetType("Prefab"))
    FAssetId Rock{};
};
```

Register it with `Types.RegisterSceneSettings<FMyGameSettings>();`, pick **Rock** in **World Settings → My Game**, and place it when the game starts:

```cpp
void MMyGame::OnStart(MApplication& Application)
{
    const FMyGameSettings Settings = FScene::GetSettings<FMyGameSettings>(Application.GetWorld());
    TResult<MEntity> Rock = Application.GetPrefabs().Instantiate(Application.GetWorld(), Settings.Rock);
    if (Rock.IsError())
    {
        FLog::Error(LogMyGame, "{}", Rock.GetError().Message);
        return;
    }
    Rock->Edit<FTransformComponent>().Local.Location = {0.0f, 300.0f, 0.0f};
}
```

It needs `Prefabs/MPrefabLibrary.h` and `Scenes/Library/FScene.h`. `Instantiate` makes the whole instance, children included, and returns its root.

Moon Miner places its ship, rocks, debris and base this way, from its **Mining Run** settings.

## Next

[Scenes and Prefabs](../Reference/ScenesAndPrefabs.md) explains how they are saved. [9. Reading Input](09-ReadingInput.md) lets the player steer.
