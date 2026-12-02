# Debug Drawing

Debug drawing shows what is normally invisible: the physics' colliders and contacts, or a game's own lines and circles, such as where an enemy plans to walk. Each kind of drawing is a **category** that people switch on and off; a call into a category that is off only looks up its name and keeps nothing. Shipping builds have no debug drawing at all.

## The categories

| Category | Group | Shows |
| --- | --- | --- |
| `colliders` | Physics | static colliders: a Collider 2D without a moving body |
| `bodies` | Physics | the colliders of kinematic and dynamic bodies |
| `triggers` | Physics | sensors |
| `contacts` | Physics | where bodies touched, for half a second, with a line along the direction from one to the other |
| `velocities` | Physics | each moving body's velocity, as where it goes in a quarter of a second |

A game adds its own. Moon Miner adds `mining.range`: how far the laser reaches from the ship, and a line to the rock it would mine.

## Switching them

- The console: `show colliders` switches a category on or off, `show all` and `show none` switch them all, and `show` alone lists them.
- The setting **`debug.Show`**: the categories that are on, separated by commas, such as `colliders,contacts`. It is kept between runs; the console's changes last until the program quits ([Settings](Settings.md#the-engines-settings)).
- The editor's viewport: **Show** lists every category by group, under the viewport's own items, and keeps the choice in `debug.Show`.

The colliders also show in the editor's edit world, which never steps, so a level can be checked before it plays.

## Drawing from gameplay

`MDebugDraw` (`Debug/MDebugDraw.h`, in the World module) is a session [subsystem](World.md#subsystems): the application adds one outside Shipping builds, and every world finds it.

```cpp
// In OnStart: the game's own category
if (MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>())
{
    Debug->AddCategory({.Name = "ai.paths", .Label = "AI Paths", .Group = "Gameplay", .Color = FColor::FromHex(0xF2A27E)});
}

// In a behaviour's OnFixedUpdate
if (MDebugDraw* const Debug = World.GetSubsystem<MDebugDraw>())
{
    Debug->Line("ai.paths", From, To);
    Debug->Circle("ai.paths", Goal, 50.0f);
}
```

| Call | Does |
| --- | --- |
| `Line(Category, From, To)`, `Circle(Category, Center, Radius)`, `Box(Category, Center, Size, Rotation)` | keeps a shape for this step, in the category's color, when the category is on; nothing when it is off |
| `AddCategory({Name, Label, Group, Color})` | a game's own category; a name already there stays as it is |
| `IsShown(Name)`, `SetShown(Name, bShown)`, `GetShownList()`, `SetShownList(List)` | which categories are on |
| `GetShapes()` | for renderers: this step's shapes |
| `FPhysics2DDebug::AddCategories(Debug)`, `FPhysics2DDebug::AddColliderShapes(Debug, World, Alpha, Out)` | the physics' categories, and the colliders' shapes from their components; Physics2D owns both, and the application adds the categories to its session's debug drawing |

Positions are in the world, in centimeters. A shape lasts until the next fixed step begins, so draw in fixed steps: a frame without a step still shows the last step's shapes. `World.GetSubsystem<MDebugDraw>()` is null in Shipping builds and in worlds without the application's session, such as a test's, so always check it.

## Where the code is

`MDebugDraw` (`Debug/MDebugDraw.h`) and its types (`Debug/DebugTypes.h`) are in the World module's `Debug` area: the one place for debug views that any module adds to. A module's own categories and shapes stay in that module, as the physics' do in `Physics2D/Debug/FPhysics2DDebug.h`.

## How it is drawn

The application draws the debug shapes after the world's sprites and before the game's `OnRender`, so the HUD stays on top. The world's render frame (`FRenderFrames::Build`) gathers the colliders' shapes, blended between the last two steps like sprites, and the shapes the step drew, where they were drawn; and `MWorldRenderer::DrawDebug` draws them. The editor's viewport draws the same shapes in Play, and the colliders of the edit world as lines in its view.

| Gives | Costs |
| --- | --- |
| draw calls go anywhere in gameplay code, with no setup and no cleanup: the shapes go away by themselves at the next step | a shape drawn in `OnUpdate` lasts only until the next fixed step, so shapes that must stay drawn are drawn every fixed step |
| colliders move smoothly between steps, like the sprites they belong to | a game's own shapes stay where the step drew them, so at a high frame rate they move in steps |
| Shipping builds carry none of it | every use checks for a null `MDebugDraw` |

## What comes next

Text labels in the world, such as entity names; shapes that last a set time; more physics views, such as joints, when the physics has them.
