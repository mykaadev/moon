# Commands and undo

The fourth step of the foundations order (after the [editor shell](EditorShell.md) and [reflection](../../Reference/Reflection.md), before scenes): every change to the edit world becomes a command, and every command can be undone. It follows the canvas's [Commands board](../UI/README.md) ("Everything is a command": the palette, the history and, later, the agent panel are three views of one registry) and the keybindings of its Project Settings board. The [reference](../../Reference/Commands.md) lists the commands and the calls.

## Decisions

| Question | Decision | Why |
| --- | --- | --- |
| One registry or several? | **one**: `MCommands` holds every command, with its id, title, inputs, shortcut and whether it can be undone; menus, shortcuts, the palette and the console all call `Run` | the board's rule: a person, the console and, later, the CLI and agents get the same checks and land in the same history. One descriptor holds both what a command is (its title, keys and inputs, for menus and shortcuts) and how it undoes, so the two can never drift apart |
| How are arguments typed? | `--name=value` words, the same everywhere; a word without dashes continues the value | the console already splits on spaces, and the CLI planned in step 5 of the roadmap takes the same words |
| What does undo keep? | for each entity a transaction touches: whether it exists, its name, its parent, and each registered component as [property text](../../Reference/Reflection.md#saving-as-text), before and after | property text is already the engine's way to write values: it is deterministic, readable when debugging, and it skips transient values, which undo must not bring back |
| How are entities found again? | an undone deletion brings the entity back with the **number it had** (`MWorld::RestoreEntity`), so later transactions and command lines still name it | undo runs last-first, so the number is always free when it comes back. Entity references in files come with scenes |
| When does a Details edit begin and end? | the transaction opens before the first change, while the value from before is still there, and closes when the field is let go: one drag is one undo step, with one `property.set` line holding the final value | a drag is one action to the person making it, so it is one undo step: the transaction starts with the drag, not with each frame of it |
| What of the play world? | it keeps **no history**: the world's commands cannot run while the game plays, and Details changes the play world at once | Stop throws the play world away; undo belongs to what is saved |
| Shortcuts while the game plays? | only the play controls listen while the game has the keyboard, so **Esc** stops the game | a stop key that always works keeps the editor in reach; the game never sees the key that stops it |
| Where does it live? | the Authoring module, which only tools link | the command registry is the authoring layer that the [Engine Guide](../EngineGuide.md#11-editor-headless-authoring-and-ai) puts under the editor, the CLI and agents |

## The parts

```text
Authoring (Developer/Authoring)
├─ MTransactions        one world's undo history: Begin · Modify · Created · End · Undo · Redo
├─ MCommands            the registry: Register · Run · RunLine · CanRun; undoable commands open a transaction
└─ FWorldCommands       entity.create · rename · delete · duplicate, component.add · remove, property.set · reset

EditorProgram
├─ MEditor              owns the edit world's history and the commands; edit.*, play.*, palette.open, file.quit;
│                       every command also in the console; shortcuts each frame
├─ SCommandPalette      Ctrl K: search, details, schema, inputs, Run
├─ SHistoryPanel        Scene.History: transactions, newest first, Undo and Redo
└─ the panels           Details, the Outliner, the Content Browser and the menus run commands
```

## Next

The CLI in one-shot and session modes, and agents, run these commands (step 5 of the roadmap). Scenes (the next foundations step) save the edit world and bring entity references, so a command line can name an entity that has no unique name.
