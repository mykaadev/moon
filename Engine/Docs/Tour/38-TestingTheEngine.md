# Testing the engine

<!-- route {"id": "testing", "family": "start"} -->

*From a check in code to a green mark in the editor, and to a test of your own.*

A test is a program that ends with 0 when all is good. This one rule is enough for checks of a single function, for pictures of a whole scene and for measurements, and the same tool runs them all. The difficult part is to make a run give the same result each time.

## [main() of the editor](01-FromSourceToProgram.md#main-of-the-editor)

<!-- stop {"id": "main-ed"} -->

## [RunEditorShell](03-Modules.md#runeditorshell)

<!-- stop {"id": "run-ed"} -->

## [CreateTools](07-TheEditor.md#createtools)

<!-- stop {"id": "ed-panels"} -->

## [Drawing the panels](07-TheEditor.md#drawing-the-panels)

<!-- stop {"id": "draw-panels"} -->

## Run All

<!-- stop {"id": "testing-start", "file": "Engine/Source/Programs/Editor/Private/Editor/TestsPanel/Libraries/LTestsLibrary.cpp", "from": "TResult<void> LTestsLibrary::Start(", "to": null, "mark": ["GetConfigurationName()", "\"--project\"", "MProjectBuildTask::CreateTool", "GetTool<MTasksTool>().Start"], "checked": "59f62063c68b"} -->

The Tests panel has no tests in it, and it runs none itself. It starts the build tool with the option `--test`, as you do on the command line, and follows it as a background task. So a test that stops its program does not stop the editor, and the editor and the command line run the same tests in the same way.

[`Engine/Source/Programs/Editor/Private/Editor/TestsPanel/Libraries/LTestsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/TestsPanel/Libraries/LTestsLibrary.cpp)

## A program for each module

<!-- stop {"id": "testing-program", "file": "Engine/Source/Programs/MoonBuild/SourceTree.cs", "from": "void AddTests(Unit Module)", "to": 22, "mark": ["/Tests\", \".cpp\"", "UnitKind.Tests", "Known[\"Doctest\"]", "/Private"], "checked": "8230d03f800c"} -->

You list a test nowhere. If a module has a folder called `Tests` with C++ files in it, the build tool makes one more program from them, such as `CoreTests`. It has the module, the modules that the tests include, and the library Doctest, which brings `main`. The tests can include the private headers of the module too, so they can check a part that no other module sees.

[`Engine/Source/Programs/MoonBuild/SourceTree.cs`](../../Source/Programs/MoonBuild/SourceTree.cs)

## [Running the tests](01-FromSourceToProgram.md#running-the-tests)

<!-- stop {"id": "build-tests"} -->

## Reading the results

<!-- stop {"id": "testing-read", "file": "Engine/Source/Programs/Editor/Private/Editor/TestsPanel/Libraries/LTestsLibrary.cpp", "from": "// \"[2/7] good   Name (1.2 s)\", and after a failed one its output", "to": "Data.Reading = bFailed ? Index : IndexNone;", "mark": ["StartsWith(\"FAILED \")", "ETestState::Failed", "Ended.Mid(Open + 2)", "Data.Reading"], "checked": "e57700231e32"} -->

The tool prints one line for each test, and the panel reads that line: the word, the name and the seconds. What comes after a failed test belongs to it, and the panel shows it when you click the test. Plain text is the only link between the two programs, so a person can read the same lines in a terminal.

[`Engine/Source/Programs/Editor/Private/Editor/TestsPanel/Libraries/LTestsLibrary.cpp`](../../Source/Programs/Editor/Private/Editor/TestsPanel/Libraries/LTestsLibrary.cpp)

## A test that is a picture

<!-- stop {"id": "testing-pictures", "file": "Engine/Source/Programs/MoonBuild/TestList.cs", "from": "// Each Tests/Golden/<Test>.toml draws a scene", "to": 11, "mark": ["/Tests/Golden", "-Golden={Golden}", "\"offscreen\""], "checked": "8dd26ea833ab"} -->

Some faults only show in the picture. For each file in `Tests/Golden` of a project, the tool starts the game with that file. The game draws a scene into an image without a window on your screen, and compares it with a stored picture. Tests with pictures run one by one, after the quick tests.

[`Engine/Source/Programs/MoonBuild/TestList.cs`](../../Source/Programs/MoonBuild/TestList.cs)

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## The same frame each time

<!-- stop {"id": "testing-steps", "file": "Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp", "from": "const float DeltaTime = Clock.BeginFrame(", "to": "RunFixedSteps(Client, GameDeltaTime);", "mark": ["Desc.Golden.IsSet()", "bGameClockStill", "GameDeltaTime"], "checked": "ea79fd8337f4"} -->

Frame 60 of a normal run differs from run to run, because each frame takes a different time. In a picture test or a benchmark, each frame counts as one fixed step, however long it took. The clock of the game also stands still while the first assets load, so a slow disk does not change what the picture shows.

[`Engine/Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp`](../../Source/Engine/Application/Private/Application/Objects/MApplicationFrame.cpp)

## Comparing two pictures

<!-- stop {"id": "testing-compare", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LGoldenImagesLibrary.cpp", "from": "for (int32 Pixel = 0; Pixel < Count; ++Pixel)", "to": null, "mark": ["Largest > Tolerance", "++Comparison.DifferentPixels", "Out[0] = Strength", "<= MaxDifferentPercent"], "checked": "ecc0779b5c4c"} -->

Two graphics cards round some pixels differently, so an exact comparison would fail on one of them. A pixel is different when one of its colors is farther off than the tolerance, and the test fails when too large a share of the pixels is different. The loop also makes a third picture: the scene in dark gray, with each different pixel in red. When the test fails, the message gives the path of the new picture and of this one.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LGoldenImagesLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LGoldenImagesLibrary.cpp)

## A test that measures

<!-- stop {"id": "testing-measure", "file": "Engine/Source/Engine/Application/Private/Application/Benchmark/Objects/MBenchmark.cpp", "from": "void MBenchmark::EndFrame(", "to": null, "mark": ["if (!bWaiting)", "IsMeasuring()", "Milliseconds[Phase].Add", "++Seen"], "checked": "709937c99670"} -->

A benchmark plays the game with the same fixed steps and writes down how long each phase of a frame takes. The first two seconds of the game are a warm-up and do not count, and a frame that waited for assets does not count either. The report has the average and the slowest hundredth, because a game with one long frame a second does not feel fast. The test of a project runs a benchmark of one second. It checks only that the game plays to the end without a crash. It sets no limit for the speed, which depends on the computer. See [Measure a change](../Technical/Profiling.md#measure-a-change).

[`Engine/Source/Engine/Application/Private/Application/Benchmark/Objects/MBenchmark.cpp`](../../Source/Engine/Application/Private/Application/Benchmark/Objects/MBenchmark.cpp)

## A test of your own

<!-- stop {"id": "testing-own", "file": "Engine/Source/Engine/Core/Tests/EasingTests.cpp", "from": "#include \"Core/Math/Libraries/LEasingLibrary.h\"", "to": null, "mark": ["#include <doctest/doctest.h>", "TEST_CASE(", "CAPTURE(Value)", "CHECK(", "doctest::Approx"], "checked": "3bdbeb197675"} -->

This is a whole test file of the engine. To write one:

1. Make a folder `Tests` in your module, beside `Public` and `Private`, and a `.cpp` file in it.

2. Include what you test and `doctest/doctest.h`.

3. Write a `TEST_CASE` whose name is a sentence that must be true. `CHECK` goes on after a fault, and `REQUIRE` ends the case. `CAPTURE` adds a value to the message.

4. Open Window > Debug > Tests, choose **Game** for the tests of your project or **Engine** for those of the engine, and click Run All.

A test of a behavior makes a world without a window, and calls its `Update`. The guide [Testing and profiling](../Guides/10-TestingAndProfiling.md) does this step by step.

[`Engine/Source/Engine/Core/Tests/EasingTests.cpp`](../../Source/Engine/Core/Tests/EasingTests.cpp)

## A picture test of your own

<!-- stop {"id": "testing-own-picture", "file": "Projects/Playground/Tests/Golden/Valley.toml", "from": "# The valley a second in", "to": "MaxDifferentPercent", "mark": ["[Golden]", "Scene", "Frames = 60", "Tolerance = 6"], "checked": "a98c4cce16b2"} -->

Put a file like this one in `Tests/Golden` of your project. `Scene` is the id of the scene, and `Frames` says how many frames run before the picture. The first run fails, because there is no picture to compare with. The message says where the new one is: look at it, and copy it beside the file as `<Test>.png`. Do the same when you change the look on purpose. Keep the size small, and select a view that shows what can break.

[`Projects/Playground/Tests/Golden/Valley.toml`](../../../Projects/Playground/Tests/Golden/Valley.toml)
