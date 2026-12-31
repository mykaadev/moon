# AI Assistants

An AI program, such as Claude Code, can work with your project while it is open in the editor. You ask in your own words, and the program looks at the scene, finds problems or makes changes. You see each change at once, and you can undo it.

![The AI Assistants window with Full chosen: what it means, the two setup buttons, and the activity](Images/Assistants-Window.png)

The window has three parts:

| Part | What it is for |
| --- | --- |
| **Off**, **Read**, **Full**, at the top | Choose what AI programs can do in this project |
| **Connect a program** | Copy the setup for your AI program |
| **Activity** | See what an AI program does now, and everything it did |

## Turn it on

1. Select **Window > AI Assistants**.
2. Choose what AI programs can do:

| Choice | They can |
| --- | --- |
| **Off** | Do nothing. No program can connect |
| **Read** | Look at the entities, values, assets, settings and log. They cannot change anything |
| **Full** | Also change the project as you can: entities, files, settings and builds |

Start with **Read**. The choice is only for this project on this computer, so a project that you download never starts with it on.

> [!WARNING]
> What an AI program reads can go to the company that makes the AI. Use **Off** for a project that must stay on your computer.

## Connect Claude Code

1. Build your project one time, so that its command-line tool exists. If it is not built yet, select **Build > Build & Run Game**.
2. In the window, click **Copy Setup for Claude Code**.
3. Paste the line into a terminal in the folder of your project, and press `Enter`.
4. Start Claude Code there, and ask it something, such as *Which lights are in the open scene?*

You do this one time for each project. The editor must be open when you ask.

## Connect another program

Many AI programs know the *Model Context Protocol*, or MCP. For these, click **Copy as JSON** and paste the text into the settings of the program. Its help tells you where they are.

## Ask for something

| You want to | Ask, for example |
| --- | --- |
| Understand a scene | *What is in this scene, and what is not used?* |
| Find a mistake | *The door does not open. Look at its values and at the log* |
| Place things (**Full**) | *Put a lamp above each table, 200 units higher* |
| Tidy up (**Full**) | *Put all trees in a folder called Forest* |
| Get a second look | *Look at the viewport. Is the scene too dark?* |
| Test your game (**Full**) | *Play the game, walk to the door, and tell me if it opens* |

## Let it play your game

With **Full**, an AI program can play. It starts the game, presses keys, waits until something happens, and looks at pictures of the viewport:

![A request that played the game: it held a key, waited until the camera moved, and took a picture](Images/Assistants-Play.png)

Try this in your project:

1. Choose **Full**, and leave the window of the editor open.
2. Ask: *Play the game, hold W for two seconds, and tell me what you see*.
3. Watch the viewport. The game runs there as if you play it.

| It can | Good to know |
| --- | --- |
| Take a picture of the viewport, of a panel or of the window | This works with **Read** too. The picture goes to the AI program, not into your project |
| Hold keys and mouse buttons | It lets go of them when its request ends, or when you click **Stop** |
| Wait until a value is right | You choose how long, or it gives up and says what the value is |
| Change values of the running game | They are gone when the game stops. Your scene stays as it is |
| Pause, and go on step by step | Good for a mistake that is too fast to see |
| Use the console commands of your game | It finds and runs them as it does those of the editor. With `console.run` it changes a setting, such as `r.VSync false`. See [Settings and Console](../Technical/SettingsAndConsole.md) |

> [!TIP]
> Keep your hands off the mouse and the keys while it plays. The game gets your input too. Move this window away from the viewport, because it shows in the pictures.

## See what it does

While AI programs can connect, the status bar at the bottom shows **AI: Read** or **AI: Full**. It lights up while a program works. Click it to open the window, or to turn the connection off.

<img src="Images/Assistants-Status.png" width="420" alt="The status bar with AI: Full, and its menu with Open AI Assistants and Turn Off">

**Activity** shows each request, the newest first:

| Label | Meaning |
| --- | --- |
| **Running** | The program works on it now. You see the command and the time |
| **Read** | It only looked at something |
| **Edited** | It changed the scene or an asset. You can undo it here |
| **Ran** | It did something else, such as start the game, open a scene or save |
| **Problem** | A command failed, or the program asked for something that you do not allow |
| **Stopped** | You stopped it, or the program left before its end |

Use **All**, **Changes** and **Problems** to choose what the list shows. Click a request to see its commands with their values, and the answer that the program got:

![A request that changed something: its commands with their values, the answer, and the Undo This button](Images/Assistants-Answer.png)

To stop a request that runs, click **Stop**. The commands that did not run yet do not run, and the program is told that you stopped it.

## Take a change back

Click the request, then click **Undo This**. It takes back what this request changed in the scene and in open assets, and nothing else. If something was changed after it, undo that first.

You can also press `Ctrl Z`. Changes that the program sent together are one step in each tab that they changed. **Edit > Undo History** marks them with **AI**, and yours with **You**:

![Undo History with a step that an AI program made and one that you made](Images/Assistants-History.png)

If one change of a group fails, the editor takes back the whole group. Changes of files, such as a new name for an asset, have their own undo in the **Content Browser**.

Nothing is saved until you save, or until the program saves with **Full**.

## Turn it off

Choose **Off** in the window, or click the text in the status bar and select **Turn Off**. The connection closes at once, also in the middle of a request.

## If something is wrong

| The program says | Do this |
| --- | --- |
| *The editor does not answer* | Open the project in the editor, and choose **Read** or **Full** |
| *The editor is minimized or busy* | Show the window of the editor. It does not work while it is minimized |
| *The person allows only reading* | Choose **Full**, if you want the program to make the change |
| *The person still changes something* | Let go of what you drag, or finish the value that you type |
| It does not know the tools | Copy the setup again. Its path changes when you move the project |

If two editors have the same project open, only the first one answers. The window of the second one tells you.

## Next

- [Commands](Commands.md): what AI programs run. Each command that you add to your game works for them too
- [Command Line](../Technical/CommandLine.md): the same commands in a terminal
