# 13. Reflecting Components

**Guide 13 of 18** · Previous: [12. Using the Editor](12-UsingTheEditor.md) · Next: [14. Commands and Undo](14-CommandsAndUndo.md) · [All guides](../README.md#guides)

The editor's Details panel shows a component's or a behaviour's values when its type is reflected: its members are marked with `MPROPERTY` and its type is registered. In this guide you reflect the drift behaviour of [guide 11](11-BuildingOnTheWorld.md), see it in the editor while the game plays, and add it to an entity by hand.

You need: the `MDrift` behaviour of [guide 11](11-BuildingOnTheWorld.md), and the editor of [guide 12](12-UsingTheEditor.md).

## Step 1: Mark the members

```cpp
// Moves its entity at a steady velocity
class MDrift final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        GetEntity().Get<FTransformComponent>().Local.Location += Velocity * FixedDeltaTime;
        Seconds += FixedDeltaTime;
    }

    /** Velocity, in centimeters per second */
    MPROPERTY(EditAnywhere, ClampMin(-2000.0f), ClampMax(2000.0f))
    FVector Velocity{};

    /** Seconds it has drifted, for people to look at */
    MPROPERTY(VisibleAnywhere, Transient)
    float Seconds = 0.0f;
};
```

`EditAnywhere` lets the editor change the value; `VisibleAnywhere` shows it read-only; `Transient` keeps it out of saved files. A member without a marker stays invisible to the engine. [Reflection](../Reference/Reflection.md#specifiers) lists every specifier, and the [types a property may hold](../Reference/Reflection.md#what-a-property-may-hold).

A component, a struct of data such as `FTransformComponent`, is reflected the same way: mark its members, then register it.

## Step 2: Register the type

Give your game class a static `RegisterComponents`:

```cpp
class MMyGameGame final : public MGame
{
public:
    static void RegisterComponents(MComponentRegistry& Types)
    {
        Types.Register<MDrift>();
    }
    ...
};
```

`IMPLEMENT_GAME` finds it, and the engine calls it before the game starts and before its first scene loads; the editor calls it when it opens. Registering tells the tools that the type exists, so they can show it, add it and save it in scenes. A component without any `MPROPERTY` cannot be registered, and a behaviour needs a constructor without arguments, since the tools make it; the build says so.

## Step 3: See it while the game plays

Build, open the editor and press **Play**. Select a rock in the Outliner: Details shows a **Drift** block, under Transform and Sprite, with its **Enabled** switch, the velocity's three numbers and the seconds greyed out. Pause, drag the velocity's Y, and press **Step**: the rock moves its new way. A value that differs from the default has an arrow at the end of its row, which sets it back.

## Step 4: Add it by hand

Press **Stop**, add an entity, and press **Add** under Details: the menu lists every registered component and behaviour the entity does not have yet, yours included. Add **Sprite** and **Drift**, pick a texture in the sprite's **Texture** menu, and give the drift a velocity. Nothing moves while you edit, because the edit world does not run; press **Play**, and the game starts with a copy of what you built, drifting.

## Next

[14. Commands and Undo](14-CommandsAndUndo.md): build a scene with commands, and undo it. [Reflection](../Reference/Reflection.md) has every call, saving as text included.
