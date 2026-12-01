# Backlog

Work that is designed or wanted, but waits so that the foundations and the editor come first. Each item says where it came from and what it needs. When an item is picked up, it moves to the [roadmap](EngineGuide.md#14-roadmap) or a design page.

## Tools

| Item | From | Needs |
| --- | --- | --- |
| **Test runner panel**: suites, smoke runs, screenshot compare, over `Build.sh --test` | step 2; [TestRunner board](UI/README.md) | the suites and `-Play -Seed -Autopilot` exist; the panel, a result format and screenshot compare are new |
| **Moon Insights viewer**: a standalone program, `.mtrace` files, channels, live connection to a game | step 2; [Insights](Insights.md) | the capture API and the overlay panel exist |
| **Read-only World panel** in the developer overlay | step 2 | declined for now; the editor's Outliner covers it |

## Gameplay and input

| Item | From | Needs |
| --- | --- | --- |
| **Cheat commands that change game state**, such as Moon Miner's `god` and `give ore` | step 2 | a way that adds no public function only for a cheat, as the coding standard asks; for example, cheats written as reflected settings the rules read |
| **Players rebinding controls**, with their bindings saved | step 2; [Input](../Reference/Input.md#what-comes-next) | a user layer for `.input` files, and a menu |
| **More than one gamepad**, for local multiplayer | step 2 | players and a gamepad per player |
| **Mouse movement and wheel as axes** | step 2 | no game needs them yet |

## Kept from earlier steps

| Item | From | Needs |
| --- | --- | --- |
| A **project-less editor**, to edit engine content without a game | the editor discussion | a decision before step 6; the plan builds one editor per project |
