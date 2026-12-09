# 10. Testing and Profiling

**Guide 10 of 12** · Previous: [9. Reading Input](09-ReadingInput.md) · Next: [11. Adding a Test Bench Scene](11-AddingATestBenchScene.md)

You will test a game rule without a window, run the tests, and find a slow frame with Insights.

You need: a project with a behavior or a rule to check (guide 6).

## 1. Test a rule

A test loads your content into a world of its own and steps it, 60 steps for each second. Moon Miner checks that the ship loses oxygen outside the base:

```cpp
TEST_CASE("Oxygen drops by 2.5 each second outside the base")
{
    FTestRun Test;
    MMiningRun& Run = *Test.Run;
    REQUIRE(Run.Reset(1).IsOk());
    LeaveBaseAndStop(Test);

    const float Before = Run.GetOxygen();
    StepFor(Test, FShipControls(), 2.0f);
    CHECK(Before - Run.GetOxygen() == doctest::Approx(5.0f).epsilon(0.01));
}
```

`FTestRun` is a small class at the top of the file: it registers the game's types, loads the Moon scene into a new world with `FScene::Load`, and adds the run to it. `StepFor` calls `World->FixedUpdate(1.0f / 60.0f)` once for each step. There is no window, no sound and no input, so the test gives the same result every time.

- `CHECK` notes a failure and goes on; `REQUIRE` stops the test.
- Put tests in your module's `Tests/` folder. They see its `Public/` headers.

## 2. Run the tests

```sh
Engine/Build.sh Debug --project Projects/MyGame --test
```

It builds, then runs every test program and prints each failure with its file and line. To run one test while you work on it:

```sh
Projects/MyGame/Binaries/Debug/MyGameTests -tc="Oxygen*"
```

## 3. Find a slow frame

Insights records every frame of Debug and Development builds. Open it with **Window → Debug → Insights** in the editor, or press **F1** in the game and choose **Window → Insights**.

![Insights with a zone selected: frame graph, timeline, timers, and the zone's details](../Images/Guide-Insights.png)

1. **Frames** draws a bar for each frame: green under 8.3 ms, orange over budget, red for a hitch over 16.7 ms. **Stop Recording** holds the frames still to look at them; **Record** takes new ones again.
2. Click a bar, or press **Next Hitch** to jump to the next red one. The timeline shows that frame's zones, in the order a frame runs them ([World](../Reference/World.md#a-frame)).
3. Click a zone. **Details** shows how long it took, its children, and a hint when there is one.
4. **Timers** adds the zones up, for this frame or the last 40. Click a timer to pick out its zones in the timeline.

Zoom the timeline with **−** and **+**, or Ctrl and the mouse wheel; **Fit Frame** shows the whole frame. The `GPU.` zones are the renderer's steps, in the order [Inside the Renderer](../Reference/Renderer.md#a-frame) draws them. To see why a step is slow, switch a view with the console's `show`: `show complexity` for overdraw, `show draws` for draw counts, `show lod` for levels of detail; [Inside the Views](../Reference/Views.md#every-mode) lists them all.

Time your own code with a zone:

```cpp
ENGINE_TRACE_SCOPE("MyGame.SpawnWave");
```

Each thread has its own track. Loading and terrain building run on worker threads, so their zones show there ([the job system](../Reference/Jobs.md)).

## 4. Save and compare

To compare two versions of your code, run `MyGame -Benchmark` with each and compare the reports; [Profiling](../Reference/Profiling.md#benchmarks) explains them.

The save button writes the frames to an `.mtrace` file in the traces folder. [How it records](../Reference/Profiling.md#how-it-records) explains what a zone costs and why GPU zones arrive two frames late. The standalone viewer, `Engine/Binaries/Debug/Insights`, lists those files under **Sessions**. While it is open, every running game or editor also shows there as a live session, so you can watch a game from outside it.

## Next

You have finished the guides. [The index](../README.md) lists every reference page by topic. [Profiling](../Reference/Profiling.md) explains channels, counters and the trace format.
