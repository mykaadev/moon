# Tests

A test is a small program that checks a part of your game. When you change something later, the tests tell you at once what broke. The **Tests** panel runs them.

![The Tests panel: a list of tests, and for the failed one the expected picture, the drawn picture and the difference](../Technical/Images/Editor-Tests.png)

## Run them

1. Open **Window > Debug > Tests**.
2. Click **Run All**. The panel builds the tests first, so the first time takes longer.
3. Look at the marks. Click a test that failed to see why.
4. Repair it, and click **Run Failed**. Only those run again.

You can go on working while they run. The status bar shows how far they are.

| To | Do this |
| --- | --- |
| Run a few | Tick them and click **Run Picked** |
| Run a whole group | Tick the group |
| See the code of a test | Select it and click **Open Code** |
| Stop | Click **Stop** |
| Test the engine itself | Click **Engine** in place of **Game** |

## Make one

There are three kinds, and the panel lists each in its own group:

| Group | What it checks | How to make one |
| --- | --- | --- |
| **Code** | A function, such as how much damage a sword does | Write a test in C++, as in [guide 10](../Guides/10-TestingAndProfiling.md) |
| **Pictures** | That a scene still looks the same | Keep a picture of the scene, with the option `-Golden` of the [program](../Technical/SettingsAndConsole.md#command-line-arguments) |
| **Editor scripts** | That a menu or a tool still works | Write the commands in a file, as in [guide 12](../Guides/12-AutomatingTheEditor.md) |

A failed picture shows three images: what the test expected, what the game drew, and the difference between them. If the new picture is the right one, keep it as the expected one.

## When something is wrong

| You see | Do this |
| --- | --- |
| "No tests" | The project has none yet. Make one as in [guide 10](../Guides/10-TestingAndProfiling.md) |
| All tests fail at the start | The code does not build. The text on the right has the first error |
| "The tests are busy. Wait, or stop them." | A run is on its way. Click **Stop** to end it |
| A test fails only sometimes | It depends on time or on chance. Give it fixed values |
