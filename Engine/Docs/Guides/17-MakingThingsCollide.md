# 17. Making Things Collide

**Guide 17 of 18** · Previous: [16. Making a Prefab](16-MakingAPrefab.md) · Next: [18. Playing Sounds](18-PlayingSounds.md) · [All guides](../README.md#guides)

Physics moves things and makes them bounce off each other, so your game code does not have to. In this guide you give a ball a body and a collider in the editor, build walls for it, watch it bounce when you play, then steer it and react to its hits from code.

You need: a project's editor, as in [guide 12](12-UsingTheEditor.md), and a world with behaviours, as in [guide 11](11-BuildingOnTheWorld.md). [2D Physics](../Reference/Physics2D.md) describes everything this guide uses.

## 1. Give a ball a body

Make an entity with a round sprite, and name it `Ball`. Under Details, press **Add** and choose **Body 2D**, then **Collider 2D**. The collider is a circle by default: set its **Radius** to half the sprite's size, so the two line up. On the Body 2D, set **Velocity** to `600, 0`: 6 meters a second, to the right.

The same from the command palette (**Ctrl K**) or the console:

```text
component.add --entity=Ball --component=Body2D
component.add --entity=Ball --component=Collider2D
property.set --entity=Ball --path=Collider2D.Radius --value=50
property.set --entity=Ball --path=Body2D.Velocity --value=[600, 0]
```

Nothing moves yet: the edit world never steps. To see the colliders, open the viewport's **Show** menu and switch on **Static Colliders** and **Moving Bodies**, or type `show colliders` and `show bodies` in the console. Press **Play**. The ball rolls off to the right, through everything.

## 2. Build walls

Press **Stop**. Make an entity named `Wall`, to the ball's right, and give it only a **Collider 2D**. A collider without a body is a static body: it never moves, and dynamic bodies bounce off it. Set its **Shape** to **Box** and its **Size** to `1000, 100`.

A box's size is like a sprite's: X runs along the way the entity faces, Y across it. An entity that is not turned faces up the screen, so this wall runs up and down, 10 meters long and 1 meter thick.

Press **Play**: the ball hits the wall and stops dead. Its **Restitution** is 0, so a bounce keeps none of its speed. Stop, set the **Restitution** of the ball's Collider 2D to `0.8`, and play again: it bounces back at most of its speed.

## 3. Add gravity

Open **World Settings** and find **Gravity** under Physics. It is zero, as a top-down game wants. Set it to `0, -980`, the Earth's pull in centimeters per second squared, and play: the ball now falls down the screen as it flies. Put a wall turned on its side under it as a floor, and it bounces to rest. Set gravity back to zero for the rest of this guide.

## 4. Steer it from code

Gameplay steers a body by setting its velocity before the physics steps, in a `PrePhysics` [behaviour](../Reference/World.md#behaviours-and-tick-groups):

```cpp
// Pushes its ball toward where the player points
class MBallSteer final : public MBehaviour
{
public:
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        GetEntity().Get<FBody2DComponent>().Velocity += Aim * (800.0f * FixedDeltaTime);
    }

    /** Where the player points, which the game sets each step */
    FVector2 Aim{};
};

// In OnStart, on the ball
Ball.AddBehaviour<MBallSteer>();

// In OnFixedUpdate: the aim for the next step
Ball.FindBehaviour<MBallSteer>()->Aim = Application.GetInput().GetAxis2D(AimAction);
```

After each step, the physics writes the ball's new place into its transform and its new speed into `Velocity`, so the next step adds to the speed the ball really has. To put a body somewhere at once, set its transform instead, and set `bTeleport` so its sprite does not slide there.

## 5. React to hits

The physics keeps the pairs that began to touch in the last step. A behaviour on the ball reads them after the physics, in the `PostPhysics` group:

```cpp
// Turns its ball orange when it hits something
class MBallHits final : public MBehaviour
{
public:
    MBallHits() { SetTickGroup(ETickGroup::PostPhysics); }

    void OnFixedUpdate(float) override
    {
        for (const FContact2D& Contact : GetWorld().GetSubsystem<MPhysics2D>()->GetContacts())
        {
            if (Contact.A == GetEntity() || Contact.B == GetEntity())
            {
                GetEntity().Get<FSpriteComponent>().Tint = FColor::FromHex(0xFF8040);
            }
        }
    }
};
```

A **sensor** is a collider that touches nothing and only notices what goes into it. Tick **Sensor** on a collider to make a goal zone: `GetContacts` reports the ball when it enters, with the zone as `A`, and `IsTouching(Zone, Ball)` stays true while the ball is inside.

## 6. Test it without a window

A test makes a world with physics of its own, then steps it:

```cpp
TEST_CASE("A ball bounces back off a wall at the restitution's share of its speed")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    World->AddSubsystem<MPhysics2D>(ETickGroup::Physics);
    // ... the ball and the wall, as above
    for (int32 Step = 0; Step < 60; ++Step)
    {
        World->FixedUpdate(1.0f / 60.0f);
    }
    CHECK(Ball.Get<FBody2DComponent>().Velocity.X == doctest::Approx(-480.0f).epsilon(0.05));
}
```

The physics gives the same results for the same steps every time, so a test can check exact outcomes.

## Next

[18. Playing Sounds](18-PlayingSounds.md): play a sound when the ball bumps a wall. [2D Physics](../Reference/Physics2D.md) describes every component and call.
