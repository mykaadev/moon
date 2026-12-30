# 16. Light and Sky

**Guide 16 of 26** · Previous: [Building Rooms](15-BuildingRooms.md) · Next: [Models and Materials](17-ModelsAndMaterials.md)

In this guide, you give the island a real sky with clouds. Then you let the sun go down, and turn on a lamp in the house.

## Before you start

- Make the house from [guide 15](15-BuildingRooms.md). At the least, you need a 3D scene with something in it that throws a shadow.

## 1. Put up a sky

The scene has a sun and a **Sky Light** from guide 13, and a black background. A **Sky** replaces both, and gives them the right colors for each time of day.

1. Select *Sun* and *Sky Light* in the Outliner, and press `Delete`.
2. Open `Atmosphere/Prefabs` in the Content Browser.
3. Drag **Sky** into the Viewport.
4. Drag **Clouds** into the Viewport.

It makes no difference where you put them. The clouds throw soft shadows on the ground, and they move while you play.

## 2. Choose the time of day

The Sky is also the sun. Its **Rotation** says where the light goes.

1. Select *Sky*.
2. Press `E`, and drag the green ring. The sun goes up and down.
3. Drag the blue ring, and the sun goes around the island.

| The sun is | You see |
| --- | --- |
| High | A blue sky and short shadows |
| Just above the horizon | A yellow and red evening, with long shadows |
| Below the horizon | Dusk, and then night |

4. Leave it a little above the horizon, so that it shines on the wall with the window.

You did not change any brightness. The camera adjusts by itself, as eyes do.

## 3. Turn on a lamp

1. Right-click the floor in the house and select **Place Here > Light > Point Light**. Call it `Lamp`.
2. Drag its blue arrow up until it hangs below the roof.
3. Set its values in Details:

| Field | Value | What it does |
| --- | --- | --- |
| **Color** | `#FFC98A` | A warm light |
| **Intensity** | `400` | How bright it is, in candela |
| **Range** | `900` | Where the light ends, in centimeters |

> [!TIP]
> Do you see no difference? By day, the sun is hundreds of times brighter than a lamp, in the game as in life. Let the sun go down.

A lamp costs time only where its **Range** reaches, so keep it as small as it looks right.

## 4. Look at the light alone

1. Click **Lit** at the top right of the Viewport and select **Lighting**. You see the light without the colors of the surfaces.
2. Select **Lit** again.
3. Open **Window > Debug > Lights**. It has all lights of the scene in one table. Turn one off with its switch to see what it does.

## 5. Save and play

1. Press `Ctrl S`, then `Alt P`.
2. Walk around the house, and then into it.

![The house in the evening sun, with long shadows and orange clouds](Images/Guide-Evening.png)

## More to try

- Set **Coverage** of the *Clouds* to `0.9` for a gray day, or to `0.2` for a clear one.
- Drag **Fog** from `Atmosphere/Prefabs` into the scene, and set **Visibility** to `8000`. Low sun makes beams in it.
- Drag **Stars** and **Moon** into the scene, and turn the Sky until it is night.

## Result

The island has a time of day. [Sky](../Technical/Sky.md), [Clouds](../Technical/Clouds.md) and [Fog and haze](../Technical/Fog.md) tell you the rest, and [Light and Exposure](../Technical/Light.md) explains the numbers.

## Next

[Guide 17: Models and Materials](17-ModelsAndMaterials.md)
