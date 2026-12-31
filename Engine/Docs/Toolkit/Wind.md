# Wind

Grass, trees and hanging signs look dead when nothing moves them. A **Wind** in the scene gives them life: it bends every mesh that is soft, in gusts that pass over the level.

![A meadow with trees and a wooden sign on chains. The grass and the trees lean away from the wind](Images/Wind-Meadow.png)

The picture shows the scene `Atmosphere/Wind` of the project Sandbox. Open it and press **Play** to see it move.

## Add a wind

1. In the **Content Browser**, open `Atmosphere/Prefabs`.
2. Drag **Wind** into the viewport. It works for the whole level, wherever you put it.
3. Rotate the entity. The wind blows along its forward arrow.

![The Wind entity in the Details panel, with Speed, Gusts and Gust Size](Images/Wind-Details.png)

| Value | What it does |
| --- | --- |
| **Speed** | How fast it blows. 200 moves leaves, 500 is a breeze, 1500 is strong and 3000 is a storm |
| **Gusts** | How much the speed comes and goes. 0 blows evenly |
| **Gust Size** | How large one gust is. Smaller gusts show as narrow waves in grass |

Nothing moves yet, because no mesh is soft. In the editor, meshes lean but do not swing. They swing while the game runs.

## Make a plant soft

1. Double-click the mesh of the plant in the **Content Browser**.
2. In the fields beside it, under **Import**, set the **Bend** of its **Softness**.

![The mesh Grass in its tab, with its values under Softness](Images/Wind-Softness.png)

Each mesh has its own softness, whatever material it wears.

| Value | What it does |
| --- | --- |
| **Bend** | How many degrees each meter of it bends in a breeze of 500 cm/s. For what hangs, how many degrees it swings out. 0 stands still |
| **Held At** | **Ground** for what stands on its origin and bends. **Top** for what hangs from its origin and swings as one piece |
| **Swings** | How often it swings in a second |
| **Flutter** | How far its leaves shake on top of that, each in its own way. Leaves are the parts that show both sides or are cut out, so a trunk stays calm |

Good values to start with:

| | Bend | Held At | Swings | Flutter |
| --- | --- | --- | --- | --- |
| Tall grass | 45 | Ground | 0.9 | 1.5 |
| A bush | 10 | Ground | 0.7 | 1 |
| A tree | 2 | Ground | 0.35 | 1.5 |
| A sign on chains | 15 | Top | 0.6 | 0 |

The origin of the mesh is what stays in place. So put the origin of grass at its roots, and that of a sign where its chains are fixed.

![The same meadow in a storm. The grass lies almost flat](Images/Wind-Storm.png)

## Shelter behind walls

Grass that lies flat right behind a wall looks wrong. Near the camera, the wind goes around everything that has a **Collider 3D**: it is calm behind a wall, bends around its ends, and is faster through a gap.

![Two walls in a meadow in strong wind. The grass behind them stands upright, and the grass beside them and in the gap lies down](Images/Wind-Walls.png)

The picture shows the scene `Atmosphere/WindAroundWalls` of the project Sandbox. There is nothing to set up: give your walls, houses and rocks a **Collider 3D**, and press **Play**.

To let the wind blow through everything:

1. Select the entity with the **Scene Settings**.
2. Click **Add Component** and choose **Wind** under the settings.
3. Turn off **Flows Around Obstacles**.

## Let plants give way

Grass that stays upright while someone walks through it looks painted. A **Plant Pusher** makes it lean away.

1. Select the character, animal or wheel.
2. In the **Details** panel, click **Add Component** and choose **Plant Pusher**.
3. Set **Radius** to a little more than half the width of the character.

![A character in tall grass. The grass behind it lies on the ground, and shows the way it came](Images/Wind-TallGrass.png)

The picture shows the scene `Atmosphere/TallGrass` of the project Sandbox. The grass stands up again after a few seconds.

Every mesh with a **Bend** gives way. The softer it is, the farther it goes: grass lies down, a bush leans, and a tree hardly moves. It works without a wind too.

Plants give way up to 16 meters from the camera. When your camera looks from high above, raise it:

1. Select the entity with the **Scene Settings**.
2. Click **Add Component** and choose **Plants**.
3. Set **Give Way Within** to how far the camera sees plants well.

## Move the air at one place

A **Wind Source** is a fan, a blast or the blades of a helicopter. It moves the air around it, on top of the wind over the level.

1. In the **Content Browser**, open `Atmosphere/Prefabs`.
2. Drag **Wind Source** into the viewport, to where the air moves.

| Value | What it does |
| --- | --- |
| **Speed** | How fast the air moves in the middle |
| **Radius** | How far it reaches. The air moves less the farther from the middle |
| **Flow** | **Along** the forward arrow for a fan, **Outward** from the middle for a blast, or **Around** the up arrow for a whirl |

[Cloth](Cloth.md) feels it too, at the place of its entity.

## See the wind

You can see the air itself. In the bar at the top of the viewport, click the eye to open **Show**, and turn on one of these under **Wind**:

| Name | What it shows |
| --- | --- |
| **Wind Arrows** | Which way the air moves. A longer arrow means faster air. Gold arrows are where a Wind Source moves it |
| **Gust Map** | How fast the air moves: blue is slow, yellow is a breeze and red is a storm |
| **Wind Sources** | How far each Wind Source reaches, and which way it blows |
| **Pushed Plants** | In purple, where something pushes plants aside |

![The two walls again. Arrows and colors on the grass show slow air behind the walls and fast air in the gap](Images/Wind-Overlays.png)

They only show the wind and change nothing. [View Modes](../Technical/Views.md#wind) explains all colors.

## Set it in your 3D editor

A model can bring its softness along, also another one for each of its parts. Give its materials these custom properties:

| Custom property | Value |
| --- | --- |
| `WindBend` | A number |
| `WindSwings` | A number |
| `WindFlutter` | A number |
| `WindHeldAt` | `Ground` or `Top` |

Give the bark and the leaves of a tree the same `WindBend` and `WindSwings`, so that they stay together. Give only the leaves a `WindFlutter`.

What you set under **Softness** in moon takes the place of all of it.

Leaves and grass show from both sides. See [Leaves, grass and fences](../Technical/Rendering3D.md#leaves-grass-and-fences).

## When something is wrong

| You see | Do this |
| --- | --- |
| You do not know where the wind blows | Turn on **Wind Arrows** under **Show > Wind** |
| Nothing moves | Press **Play**. Look for an active Wind in the scene, and for a **Bend** above 0 in the mesh |
| A mesh moves away from the ground | Its origin is not at its roots. Move the origin in your 3D editor |
| Leaves come off their branches | The materials of the model have different values. Give them the same `WindBend` and `WindSwings`, or set **Bend** under **Softness** |
| Grass stays upright around a character | Give its mesh a **Bend**, and look at the **Radius** of the Plant Pusher. Far from the camera, raise **Give Way Within** |
| Grass behind a wall is not calm | Give the wall a **Collider 3D**, press **Play**, and move the camera closer: it works up to about 25 meters away |
| A message about several Winds | Only the first one blows. Remove the others |

## More

[Wind for programmers](../Technical/Wind.md) shows how code reads the wind, and what it costs.
