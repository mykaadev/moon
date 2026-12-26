# 10. Testing and Profiling

**Guide 10 of 12** · Previous: [Showing a Score](09-ShowingAScore.md) · Next: [Sharing a Game](11-SharingAGame.md)

In this guide, you check two things about your game: that the code is correct, and that the game is fast.

## Before you start

- Finish the game from [guide 9](09-ShowingAScore.md).

## 1. Write a test

A **test** is a small piece of code that runs your code and checks the result. This one checks that `BSpinBehavior` turns an entity by 90 degrees in one second.

1. Make a folder called `Tests` in `Source/CoinPilot`.
2. Make a file called `SpinTests.cpp` in it:

```cpp
#include "CoinPilot/Behaviors/BSpinBehavior.h"
#include "World/Objects/MWorld.h"

#include <doctest/doctest.h>

TEST_CASE("Spin turns its entity")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    FEntity Coin = World->CreateEntity("Coin");
    Coin.AddComponent<CTransformComponent>();
    Coin.AddBehavior<BSpinBehavior>().Speed = 90.0f;

    World->Update(1.0f);

    const FRotator Turned = Coin.GetComponent<CTransformComponent>().Local.Rotation.ToRotator();
    CHECK(Turned.Yaw == doctest::Approx(90.0f));
}
```

The test makes a world without a window, puts one coin in it and lets one second go by. *Yaw* is the angle around the Z axis.

## 2. Run the test

1. Select **Window > Debug > Tests** in the Editor.
2. Click **Run All**. The Editor builds the project first, then runs your test and some tests of its own.

A green mark means that a test is good.

3. Change `90.0f` in the `CHECK` line to `80.0f`, and run it again. The test is red now. Click it to see the two numbers and the line.
4. Change the number back.

> [!TIP]
> You can do the same without the Editor: `Engine\Build.bat --project Projects\CoinPilot --test`.

## 3. Find slow frames

A game draws a picture, called a **frame**, many times each second. For 60 frames each second, a frame has 16.7 milliseconds. **Insights** is the tool that shows where this time goes.

1. Open CoinPilot in the Editor.
2. Press `Alt P`.
3. Select **Window > Debug > Insights**. It records already.
4. Wait some seconds, then click **Stop Recording**. To record again, click **Record**.

![Insights, with a row of bars for the frames and a list of timers below it](Images/Guide-Insights.png)

5. Click the tallest bar. Each bar is one frame, and a tall bar is a slow frame.
6. Read the **Timers** list. It shows the parts of that frame and the time of each one.

> [!TIP]
> Ignore `Present` when you look for a problem. Usually it is only the game's wait for the screen.

CoinPilot is so small that all its frames are fast. In a larger game, this is how you find the slow part.

## Result

You have a test that protects your code, and you know where to look when a game is slow. [Profiling](../Technical/Profiling.md) explains Insights in full.

## Next

[Guide 11: Sharing a Game](11-SharingAGame.md)
