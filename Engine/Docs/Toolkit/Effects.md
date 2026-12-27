# Effects

Fire, smoke, sparks, snow: an **Effect** is made of many small pictures that move, called particles. moon comes with some that are ready to use.

![A campfire in the evening, with flames, dark smoke that the wind takes along, and sparks](Images/Effects-Campfire.png)

The picture shows the scene `Effects/Campfire` of the project Sandbox.

## Add an effect

1. Select an entity, or make a new one where the effect should be.
2. Click **Add Component** and choose **Effect**.
3. In **Effect**, pick one, such as **Fire**.

![Smoke, a fire, a magic glow and a fountain on four stands, while snow falls](Images/Effects-ReadyMade.png)

| Effect | What it is |
| --- | --- |
| **Fire** | Flames, smoke and sparks. Put a **Point Light** above it, as particles give no light to other things |
| **Smoke** | White smoke that rises |
| **Explosion** | A flash, a ball of fire, smoke and sparks. It plays once |
| **Magic** | Lights that whirl up around a glow. They go along when the entity moves |
| **Fountain** | Drops that rise and fall |
| **Snow** | Flakes that fall out of a flat box, 16 meters wide |

They feel the [wind](Wind.md) of the scene.

![An explosion right after it starts, and half a second later](Images/Effects-Explosion.png)

## Change how it plays

| Property | What it does |
| --- | --- |
| **Plays** | Turn it on to start the effect. Turned off, no more particles appear, and those there live on |
| **Tint** | Multiplies the color of all its particles |
| **Draw Order** | In a 2D scene, its place among the sprites: a higher one is in front |
| **Values** | Numbers that the effect lets you change, by name |

The scale of the entity makes the effect larger or smaller.

## Use it in a 2D scene

The same effects work in 2D. Give the **Effect** a **Draw Order** between those of the sprites that it should lie between.

![A 2D scene: a fire between two characters, one behind its smoke and one in front of it](Images/Effects-Flat.png)

## When something is wrong

| You see | Do this |
| --- | --- |
| Nothing | Check that **Plays** is on and that **Effect** is set. An effect like **Explosion** is over after a few seconds |
| Too small or too large | Change the scale of the entity |
| It stops at the ground with a hard line | Raise **Softness** in the look of its emitter |
| Smoke does not drift | Add a **Wind** to the scene |

## More

[Effects for programmers](../Technical/Effects.md) shows how to play one from code, and how to add your own modules.
