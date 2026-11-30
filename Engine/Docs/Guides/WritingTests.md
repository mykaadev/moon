# Writing Tests

Any module, engine or game, can have unit tests. They use [doctest](https://github.com/doctest/doctest), a small test framework.

A test protects behavior. A test is not a goal. The full rules are in the Tests section of the [Coding Standard](../Reference/CodingStandard.md#tests); this guide shows how to follow them.

## Decide if a test is necessary

Add a test only when it protects something real:

- an invariant that is easy to break and hard to see: math and coordinate conventions, a save and reload round trip, a parser, a lifetime rule;
- a bug that you fixed and that can come back: the test fails before the fix and passes after it;
- a public contract that other code depends on.

"No test" is a correct answer. Write the reason in your report. Do not write a test that repeats the implementation, tests a trivial getter, or only shows that the code runs without a crash.

## Add a test

1. Create a `Tests/` folder in the module, next to `Public/` and `Private/`.
2. Add a file named `<Thing>Tests.cpp`:

   ```cpp
   #include "Combat/Weapon.h"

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

## Run tests

```sh
Engine/Build.sh Debug --test                          # engine tests
Engine/Build.sh Debug --project Projects/Sandbox --test   # a project's tests
```

Use Debug: its sanitizers catch memory and undefined-behavior bugs that might pass silently otherwise.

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
| `REQUIRE(Expression)` | must be true; stops this test if it is not. Use it before code that would crash otherwise, such as `GetValue()` on a result. |
| `CHECK(Value == doctest::Approx(1.5f))` | floating-point comparison with a tolerance |

## When a test fails

- Fix the code. A failing test is information about the code, not an obstacle.
- Do not weaken an assertion, widen a tolerance, change an expected value, skip a test, or delete a test only to make it pass.
- If the test itself is wrong, show why from the design, then change it, and write the reason in your report.

## Tips

- Test files can have helper headers in `Tests/`; include them as `#include "MyHelpers.h"`.
- Tests that touch files work in a new temporary folder (`FFileSystem::GetTempDirectory()` plus a new GUID) and delete it afterwards.
- `static_assert` checks constexpr code at compile time, at no runtime cost.
- Build Debug and run all tests before each commit. Debug uses AddressSanitizer and UndefinedBehaviorSanitizer.

## Smoke tests

Each game project gets a smoke test automatically: it starts the game with an invisible window, runs 10 frames, and passes if the game exits cleanly. It catches crashes at startup.
