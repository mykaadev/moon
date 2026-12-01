# 14. Commands and Undo

**Guide 14 of 16** · Previous: [13. Reflecting Components](13-ReflectingComponents.md) · Next: [15. Making a Level](15-MakingALevel.md) · [All guides](../README.md#guides)

Every change you make in the editor is a command, and every command can be undone. In this guide you build a small scene three ways (with the palette, with the console, and with a script on the command line), look at its history, and undo it.

You need: a project's editor, as in [guide 12](12-UsingTheEditor.md). The examples use Moon Miner.

## Step 1: Run a command from the palette

Open the editor and press **Ctrl K**, or click **Run a command…** in the menu bar. Type `create`: the list keeps **Create Entity**, and the right side shows what it does, its inputs as a schema, and the line that does the same in the console. Type `--name=Base` in the inputs field and press **Enter**. An entity named Base appears in the Outliner, selected, in the middle of the view.

## Step 2: Run commands from the console

Press **`** to open the console, and type:

```text
component.add --component=Sprite
property.set --path=Sprite.Size --value=[300, 300]
property.set --path=Sprite.Tint --value="#7FD1B9FF"
```

Each line prints what it did, such as `Set Sprite.Size of 'Base': [100.0, 100.0] → [300.0, 300.0].` Without `--entity`, the commands work on the selected entity. Try a wrong value, `property.set --path=Sprite.Size --value=[-5, 1]`: the command refuses it, because the size's `ClampMin` is 0, and the size stays as it was. Type `help` to see every command with its inputs.

## Step 3: Look at the history and undo

Close the console with **`**, then open **Edit → History**. Each change is a row, the newest first: **Create Entity** from the palette (You), then the three from the console (Console). Click a row to see its command line. Press **Ctrl Z** twice: the tint and then the size go back, and their rows fade and are struck through above a blue line that says where you are. Press **Ctrl Y** once to make the size again.

Now change something in Details: drag the **Draw Order** number. The whole drag is one row, **Edit Sprite**, with one `property.set` line that holds the value you let go at. Press **Del** with Base selected, then **Ctrl Z**: Base comes back with its sprite, as it was.

## Step 4: Script it

The same lines run from the command line with `-Exec`, joined by `;`. Close the editor and run:

```bash
cd Projects/MoonMiner
./Binaries/Development/MoonMinerEditor '-Exec=entity.create --name=Rock --location=[0, 400, 0];component.add --component=Sprite;entity.duplicate;edit.undo'
```

The editor opens with Rock, its sprite, and an undone duplicate in History. Scripts, tests and, later, agents build scenes this way.

## Next

[15. Making a Level](15-MakingALevel.md): save what you built as a level, and start the game in it. [Commands and Undo](../Reference/Commands.md) lists every command and how to write one.
