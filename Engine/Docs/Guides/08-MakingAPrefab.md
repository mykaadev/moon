# 8. Making a Prefab

**Guide 8 of 26** · Previous: [Making Things Collide](07-MakingThingsCollide.md) · Next: [Showing a Score](09-ShowingAScore.md)

In this guide, you turn the coin into a prefab and fill the scene with coins.

A **prefab** is an entity that you keep as an asset. Each copy that you place is an **instance**. When you change the prefab, all of its instances change too.

## Before you start

- Make a coin that the ship can collect, as in [guide 7](07-MakingThingsCollide.md).

## 1. Make the prefab

1. Right-click the coin in the Viewport.
2. Select **Make Prefab**.
3. Find the new prefab in the Content Browser, in `Prefabs/Coin`.

The coin in your scene is now the first instance. Details now shows the name of the prefab at the top. Click the name to see what you can do with it.

## 2. Place more coins

1. Drag the `Coin` prefab from the Content Browser into the Viewport.
2. Do this again until you have about eight coins.
3. Save the scene.
4. Press `Alt P` and collect them.

> [!TIP]
> To copy a coin, click it in the Viewport and press `Ctrl D`. Then drag the copy to a new place.

## 3. Change them all

Now see why this is useful. The coins are a little small, so make them larger.

1. Double-click the `Coin` prefab in the Content Browser. It opens in its own tab.
2. Select *Coin* in the Outliner.
3. Set **Size** in **Sprite** to `96` and `96`.
4. Set **Radius** in **Collider 2D** to `48`.
5. Press `Ctrl S`.
6. Click the *Field* tab to go back to your scene.

All eight coins are larger.

## 4. Change only one

An instance can also have a value of its own.

1. Select one coin in the scene.
2. Set **Speed** in **Spin** to `400`.
3. Press `Alt P`.

Only that coin spins fast. You have three choices for a change like this. The last two are in the menu that opens when you click *Coin* at the top of Details:

| Choice | What happens |
| --- | --- |
| Do nothing | Only this instance keeps the change |
| **Apply to Prefab** | The prefab gets the change, and so do all the instances |
| **Revert to Prefab** | The instance becomes the same as the prefab again |

4. Save the scene.

## Result

The scene is full of coins, and you can change all of them in one place. [Scenes and prefabs](../Technical/ScenesAndPrefabs.md) tells you more.

## Next

[Guide 9: Showing a Score](09-ShowingAScore.md)
