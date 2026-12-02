# 6. Writing Tests

**Guide 6 of 18** · Previous: [5. Building Tool UI](05-BuildingToolUI.md) · Next: [7. Adding a Module](07-AddingAModule.md) · [All guides](../README.md#guides)

Any [module](../Reference/Architecture.md#modules), engine or game, can have unit tests. They use [doctest](https://github.com/doctest/doctest), a small test framework.

A test protects behavior. A test is not a goal. The full rules are in the [Tests section of the Coding Standard](../Reference/CodingStandard.md#tests); this guide shows how to follow them.

You need: a project, as in [guide 2](02-CreatingAProject.md). Its gameplay module can have tests right away.

## Step 1: Decide if a test is necessary

Add a test only when it protects something real:

- an invariant that is easy to break and hard to see: math and coordinate conventions, a save and reload round trip, a parser, a lifetime rule;
- a bug that you fixed and that can come back: the test fails before the fix and passes after it;
- a public contract that other code depends on.

"No test" is a correct answer. Write the reason in your report. Do not write a test that repeats the implementation, tests a trivial getter, or only shows that the code runs without a crash.

## Step 2: Keep the rules apart from the drawing

Game rules are easiest to test when they know nothing of keys and drawing. On the [world](../Reference/World.md), rules are behaviours on entities, or subsystems for rules over the whole world; the game hands them the controls and the engine draws the sprites. A test makes a world of its own, adds them, and steps it:

```cpp
TUniquePtr<MWorld> World = MWorld::Create();
MMiningRun::AddSubsystems(*World);
MMiningRun Run(*World);
Run.Reset(1);
Run.SetControls(Controls);
World->FixedUpdate(1.0f / 60.0f);
CHECK(Run.GetOxygen() == doctest::Approx(100.0f));
```

Put the rules header in the module's `Public/` folder, so the tests can include it. Moon Miner does this: see its [rule tests](../../../Projects/MoonMiner/Source/MoonMiner/Tests/MiningRunTests.cpp).

## Step 3: Add a test

1. Create a `Tests/` folder in the module, next to `Public/` and `Private/`.
2. Add a file named `<Thing>Tests.cpp`:

   ```cpp
   #include "Combat/FWeapon.h"

   #include <doctest/doctest.h>

   TEST_CASE("FWeapon::Hit never takes health below zero")
   {
       FWeapon Sword{.Damage = 10};
       CHECK(Sword.Hit(100) == 90);
       CHECK(Sword.Hit(5) == 0);
   }
   ```

Every `.cpp` in `Tests/` is compiled into one program named `<Module>Tests`, which is registered as a test.

- The name of a `TEST_CASE` states the behavior that it protects.
- Take the expected values from the design, the math, or a known reference. Never copy them from the current output of the code.
- Test through the public API. Do not add a public function, a flag, or a special case to production code only for a test.

## Step 4: Run tests

```sh
Engine/Build.sh Debug --test                              # engine tests
Engine/Build.sh Debug --project Projects/Sandbox --test   # a project's tests
```

Use Debug: its sanitizers catch memory and undefined-behavior bugs that might pass silently otherwise. [Build configurations](../Reference/BuildSystem.md#build-configurations) lists what each configuration turns on.

Run one test program directly for more detail:

```sh
Engine/Binaries/Debug/CoreTests
Engine/Binaries/Debug/CoreTests --test-case="*TArray*"   # only matching tests
```

## The checks you will use most

| Check | Meaning |
| --- | --- |
| `CHECK(Expression)` | must be true; the test continues if it is not |
| `CHECK_FALSE(Expression)` | must be false |
| `REQUIRE(Expression)` | must be true; stops this test if it is not. Use it before code that would crash otherwise, such as `GetValue()` on a [`TResult`](../Reference/CoreTypes.md#results-tresultt) |
| `CHECK(Value == doctest::Approx(1.5f))` | floating-point comparison with a tolerance |

## When a test fails

- Fix the code. A failing test is information about the code, not an obstacle.
- Do not weaken an assertion, widen a tolerance, change an expected value, skip a test, or delete a test only to make it pass.
- If the test itself is wrong, show why from the design, then change it, and write the reason in your report.

[When a test fails](../Reference/CodingStandard.md#when-a-test-fails) in the Coding Standard has the full rule.

## Tips

- Test files can have helper headers in `Tests/`; include them as `#include "MyHelpers.h"`.
- Tests that touch files work in a new temporary folder ([`FFileSystem::GetTempDirectory()`](../Reference/CoreUtilities.md#ffilesystem-the-disk) plus a new [GUID](../Reference/CoreUtilities.md#guids-fguid)) and delete it afterwards.
- `static_assert` checks constexpr code at compile time, at no runtime cost.
- Build Debug and run all tests before each commit. Debug uses AddressSanitizer and UndefinedBehaviorSanitizer.

## Smoke tests

Each game project gets a smoke test automatically: it starts the game with an invisible window, runs 10 frames, and passes if the game exits with code 0. It catches crashes at startup, and assets that fail to load when the game calls `RequestExit(1)`. [Automated runs](../Reference/EngineModule.md#automated-runs) shows how to drive a game from a script.

## Next

[7. Adding a Module](07-AddingAModule.md): split your code into modules, in a game or in the engine.
