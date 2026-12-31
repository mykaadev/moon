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
| **Sparks** | Sparks as from welding. They bounce off what has a collider |
| **Rain** | Rain that splashes where it lands, 16 meters wide. Give the floors and roofs a collider |
| **Trail** | A band of light behind what moves. Put it on a sword, a bullet or a bird |
| **Fireworks** | Rockets with trails that burst into stars |
| **Leaves** | Leaves that tumble down out of a flat box, 5 meters wide |
| **Ripples** | Rings of raindrops on still water. Place it on the water |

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

## Play one at the right moment

| When | Do this |
| --- | --- |
| A foot comes down, or a sword hits | Add the notify **Play Effect** to the sequence in its [animation set](AnimationSets.md) |
| Something happens in a quest or a cutscene | Add the step **Play Effect** to the [flow](Flows.md) |
| Your code decides | See [Effects for programmers](../Technical/Effects.md#play-an-effect-in-code) |

Use effects that end by themselves for this, such as **Explosion**.

## Make your own effect

1. In the **Content Browser**, right-click the empty ground and select **New > Effect**. Or start from one that comes with the engine: open it, and click **Copy to Change**. They are in `Particles/Effects`.
2. Double-click it.

![The window of an effect: the fire plays in the middle, its three emitters are bars below, and what the chosen one does is on the right](Images/Effects-Window.png)

The effect plays all the time, also while you change it. The left mouse button turns the view, the right one moves it, the wheel comes nearer and `F` fits the effect again. **2D** shows it as in a 2D scene.

### Emitters

An effect has **emitters**, such as the flames, the smoke and the sparks of a fire. Each is a bar on the timeline, with how many particles it has now.

- **Add Emitter** adds simple dots, or a copy of an emitter of another effect.
- Drag a bar to start it later. Drag its end to let it run longer.
- Right-click a bar to leave the emitter out for a moment, to copy it or to delete it.
- The lowest bar is drawn over the others. **Bring Forward** and **Send Back** in the same menu change that.
- Drag the playhead to see the effect at that time.

### Modules

Click a bar. The column on the right has all that this emitter does, in six groups: when particles appear, where, what they are like at first, the forces on them, how they change over their life, and what they hit.

![The menu of the group Forces: Gravity, Wind, Drag, Turbulence and Pull](Images/Effects-Modules.png)

The **+** of a group adds a **module**, which does one thing. The eye leaves a module out, and the cross removes it. Below the modules is **What They Look Like**: the picture, whether it shines, and whether it hides what is behind it. Its arrow changes from pictures to a [band](#draw-a-band) or to [meshes](#throw-stones-and-debris).

### Lie on the ground, or tumble

![Rings on the ground, a puddle around a post, a dark mark on a slope, and leaves that turn as they fall](Images/Effects-OnTheGround.png)

**Faces** in the **Look** says which way each picture looks:

| Choice | Use it for |
| --- | --- |
| **Camera** | Smoke, sparks, and most others |
| **Up** | What lies on the ground, such as puddles, scorch marks and magic circles. Turn the entity to lay it on a slope |
| **Way** | What faces the way it goes, such as a ring of air |
| **Tumbles** | Leaves and paper. **Spin** in the module **Turn** says how fast they turn over |

With **Up**, **Lift** says how far into the ground the picture still shows. Use more on uneven ground. Use less when it shows on feet that stand in it.

**Nearest** leaves out particles close to the camera, such as rain in front of a camera high above.

### Draw a band

![Trails of light whirl around a post, and a cart leaves tracks on the ground](Images/Effects-Ribbons.png)

A trail, a beam or the track of a tire is one band that goes from particle to particle.

1. Click the arrow of **What They Look Like**, and choose **Ribbon**.
2. In **Rate**, let about 60 appear each second. More make a rounder band.
3. Put the effect on an entity that moves, such as a sword. The band stays behind it.

A trail shows nothing while it stands still. So the preview moves the effect in a circle. **Move** above it turns that on and off.

| Property | What it does |
| --- | --- |
| **Texture** | The picture on the band. Without one, the band is soft at its edges |
| **Texture Length** | How much of the band one picture covers, such as one part of a tire's tread. 0 stretches it over the whole band |
| **Faces** | **Camera** for trails and beams, **Up** for what lies on the ground |

The **Size** of the particles is how wide the band is. With **Size over Life** it gets thinner towards its end, and with **Color over Life** it fades.

For tracks, use **Over Distance** in place of **Rate**. So a cart that stands still leaves none.

To give each rocket or each spark a band of its own, let the emitter [wait for the other one](#let-one-emitter-start-another), with **Lives**.

### Throw stones and debris

![Rocks roll off a roof and pile up at a wall, each with its shadow](Images/Effects-Meshes.png)

Each particle can be a mesh of its own, with shadows and the light of the scene.

1. Click the arrow of **What They Look Like**, and choose **Mesh**.
2. Pick the **Mesh**, such as a rock. **Material** can give it another one.
3. In **Turns**, choose how it turns:

| Choice | Use it for |
| --- | --- |
| **Upright** | What stands, such as mushrooms that grow out of the ground |
| **Way** | What points where it goes, such as arrows |
| **Tumbles** | Stones, wood and shells. **Spin** in the module **Turn** says how fast |

**Size** is how long the longest side of the mesh is. A mesh does not fade, so let it shrink at the end with **Size over Life**.

With **Collide**, a piece hits things as a ball would. So a box can come to rest on a corner.

Turn **Cast Shadows** off for many small pieces. It is faster.

### Let them hit things

![Sparks jump down some steps, and stones roll off a roof and stop at a wall](Images/Effects-Collisions.png)

1. In the group **What They Hit**, add the module **Collide**.
2. Give the floor and the walls of your scene a **Collider 3D**, or a **Collider 2D** in a 2D scene.

| Property | What it does |
| --- | --- |
| **Bounce** | How high particles bounce. With 0 they stay where they land |
| **Friction** | How much a surface holds on to them. Use little for sparks, and much for sand |
| **Radius** | How much of a particle stays above the ground |
| **Goes** | Particles are gone once they hit something, such as rain |

The preview has no scene, so it gets a floor. **Floor** above the preview says how high it is.

Sparks that only need a flat floor can use the module **Ground** instead. It needs no collider, and costs less.

### Let one emitter start another

![Rain splashes on the ground, on boxes and on a roof, and it stays dry under the roof](Images/Effects-Rain.png)

A splash where a drop lands, a trail behind a rocket, stars where it bursts: each is an emitter that waits for another one.

1. Add an emitter for what should appear, such as the splash. Remove its **Rate**.
2. In the first group, add the module **After Another**.
3. In **Emitter**, pick the one to wait for, such as the drops.
4. In **When**, pick the moment.

| When | Use it for |
| --- | --- |
| **Appears** | A flash where a shot starts |
| **Hits** | Splashes and dust where something lands. The other emitter needs **Collide** or **Ground** |
| **Goes** | What bursts at the end, such as a rocket |
| **Lives** | A trail. **Count** says how many appear in each second behind each particle |

**Keep Speed** says how much of the other particle's speed the new ones get. **Take Color** gives them its color.

![Rockets with trails burst into stars of their own color](Images/Effects-Fireworks.png)

The bar of such an emitter says **after another**, as it has no time of its own.

### Numbers

Most numbers have a small arrow. It says where the number comes from:

| Choice | Use it for |
| --- | --- |
| **Always the Same** | One number |
| **Between Two** | Another one for each particle, so that they do not look alike |
| **Along a Curve** | A number that changes while the emitter runs |
| **From a Value** | A number that your game sets while the effect plays, such as how hard an engine works |

### Colors over the life

![The colors of a flame: from orange that is not there yet, over yellow, to a red that fades](Images/Effects-Colors.png)

The bar shows the color from when a particle appears, on the left, until it goes. Double-click it to add a color. Drag a mark to move its color, and click it to change it. The squares show through where a particle does.

### Try it: sparks

1. Make a new effect, and open it.
2. In **Rate**, set **Each Second** to 60.
3. In **Speed**, set **Speed** to 300 and 600, and **Spread** to 40.
4. In **Size**, set **Size** to 3.
5. In the **Look**, set **Blend** to **Add**, **Brightness** to 10 and **Stretch** to 0.03.
6. In **Color over Life**, make the first color yellow and the last one red.

## Use it in a 2D scene

The same effects work in 2D. Click an empty place in the viewport and turn on **2D Scene** in the World Settings. Then give the **Effect** a **Draw Order** between those of the sprites that it should lie between.

![A 2D scene: a fire between two characters, one behind its smoke and one in front of it](Images/Effects-Flat.png)

## When something is wrong

| You see | Do this |
| --- | --- |
| Nothing | Check that **Plays** is on and that **Effect** is set. An effect like **Explosion** is over after a few seconds |
| Too small or too large | Change the scale of the entity |
| Holes in what lies on the ground | Raise **Lift** in its **Look** |
| It stops at the ground with a hard line | Raise **Softness** in the look of its emitter |
| Sparks fall through the floor | Add the module **Collide** to their emitter, and a **Collider 3D** to the floor |
| Smoke does not drift | Add a **Wind** to the scene, and the module **Wind** to its emitter |
| A bar has a warning | The emitter has as many particles as **Most at Once** allows. Raise it, or let fewer appear |
| An emitter that waits for another shows nothing | Check the name in **Emitter**. For **Hits**, the other one needs **Collide** or **Ground** |
| A new emitter shows nothing | It needs a module in the first group, such as **Rate** |

## More

[Effects for programmers](../Technical/Effects.md) shows how to play one from code, and how to add your own modules.
