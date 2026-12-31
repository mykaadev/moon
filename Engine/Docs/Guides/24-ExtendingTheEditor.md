# 24. Extending the Editor

**Guide 24 of 26** · Previous: [Settings and Commands](23-SettingsAndCommands.md) · Next: [Adding a Picture Effect](25-AddingAPictureEffect.md)

In this guide, you add a panel of your own to the Editor. It puts copies of an entity in a ring, for a stone circle or for lamps around a house.

A tool like this pays off when you do the same steps again and again. It is code of the Editor, and it must not go into the game. So it gets a module of its own: an **editor module**.

## Before you start

- Have a 3D project with a scene and some C++ code, such as Island after [guide 23](23-SettingsAndCommands.md). The code of the game does not matter here.

## 1. Make the module

A module is a folder in `Source` with a `.cs` file that names what it uses.

1. Make the folder `Source/IslandEditor`, and the folder `Private` in it.
2. Make `IslandEditor.cs` in `Source/IslandEditor`:

```csharp
class IslandEditor : EditorModule
{
    string[] Dependencies = ["Application", "Authoring", "EditorFramework", "UI"];
}
```

`EditorModule` is what keeps it out of the game. `Authoring` has the commands that change scenes, and `EditorFramework` has the panels.

3. Make `MIslandEditorModule.cpp` in `Private`. The build looks for this name:

```cpp
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "IslandEditor/RingPanel/Tools/MRingTool.h"

// The tools that help to build the island
class MIslandEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FEditorToolDesc Ring;
        Ring.Id = MRingTool::ToolId;
        Ring.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool> { return MakeUnique<MRingTool>(Editor); };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Ring));
    }
};

IMPLEMENT_MODULE(MIslandEditorModule)
```

The Editor is not there yet when modules register, so the module gives it a function that makes the tool later.

## 2. Write the panel

1. Make the folder `IslandEditor/RingPanel/Tools` in `Private`, and the file `MRingTool.h` in it:

```cpp
#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The Ring panel of the editor: puts copies of the selected entity in a ring around it
class MRingTool final : public MEditorTool
{
public: // Functions
    static constexpr FName ToolId = FName("Island.Ring");

    explicit MRingTool(class IEditorContext& InEditor);

    void AddViewShapes(TArray<struct FDebugShape>& Out) const override;

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Makes the ring */
    TResult<FCommandResult> MakeRing();

    /** Where copy number Index goes */
    [[nodiscard]] FVector GetPlace(int32 Index) const;

private: // Variables
    class IEditorContext& Editor;

    /** How many copies there are */
    int32 Count = 8;

    /** How far they are from the middle, in centimeters */
    float Radius = 400.0f;
};
```

2. Make `MRingTool.cpp` beside it:

```cpp
#include "IslandEditor/RingPanel/Tools/MRingTool.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "World/Debug/Types/DebugTypes.h"
#include "World/Objects/MWorld.h"

MRingTool::MRingTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    FUIPanelDesc Panel(ToolId, "Ring");
    Panel.bMainSection = true;
    Panel.DefaultSize = FVector2(320.0f, 200.0f);
    Panel.Draw = [this]() { Draw(); };
    RegisterPanel(MoveTemp(Panel));

    FCommandDesc Ring("island.ring", "Make a Ring");
    Ring.Category = "Island";
    Ring.Description = "Puts copies of the selected entity in a ring around it.";
    Ring.Shortcut = "Ctrl Alt O";
    Ring.Menus = {"MainMenu.Entity"};
    Ring.bUndoable = true;
    Ring.Run = [this](const FCommandArguments&) { return MakeRing(); };
    RegisterEditCommand(MoveTemp(Ring));
}

void MRingTool::Draw()
{
    const FEntity Middle = Editor.GetSelection();
    if (!Middle.IsValid())
    {
        LUILibrary::TextWrapped("Select an entity to copy.", EUITone::Muted);
        return;
    }
    if (LUILibrary::BeginProperties("Ring"))
    {
        LUILibrary::Property("Around");
        LUILibrary::Text(Middle.GetName());
        LUILibrary::Property("Copies");
        LUILibrary::DragInt("Copies", Count, 1, 100);
        LUILibrary::Property("Radius");
        FUIDragFloat Options;
        Options.Min = 50.0f;
        Options.Max = 5000.0f;
        Options.Unit = "cm";
        LUILibrary::DragFloat("Radius", Radius, Options);
        LUILibrary::EndProperties();
    }
    if (LUILibrary::Button("Make the Ring", EUIButton::Primary))
    {
        Editor.RunCommand("island.ring");
    }
}

FVector MRingTool::GetPlace(int32 Index) const
{
    const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Index) / static_cast<float>(Count);
    const FVector Middle = Editor.GetSelection().ComputeWorldTransform().Location;
    return Middle + FVector(LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle), 0.0f) * Radius;
}

void MRingTool::AddViewShapes(TArray<FDebugShape>& Out) const
{
    const bool bShown = Editor.GetApplication().GetUI().IsPanelShown(ToolId);
    if (!bShown || Editor.IsPlaying() || !Editor.GetSelection().IsValid())
    {
        return;
    }
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FDebugShape Point;
        Point.Type = EDebugShape::Point3D;
        Point.From = GetPlace(Index);
        Point.Thickness = 12.0f;
        Point.bOnTop = true;
        Point.Color = FColor(255, 170, 60);
        Out.Add(Point);
    }
}

TResult<FCommandResult> MRingTool::MakeRing()
{
    // The places first, as each copy takes the selection
    const FEntity Middle = Editor.GetSelection();
    if (!Middle.IsValid())
    {
        return MakeError("Select an entity to copy.");
    }
    TArray<FVector> Places;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Places.Add(GetPlace(Index));
    }
    const FQuat Rotation = Middle.ComputeWorldTransform().Rotation;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const TOptional<FCommandResult> Copied = Editor.RunCommand(
            "entity.duplicate", FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Middle)));
        if (!Copied.IsSet())
        {
            return MakeError("'{}' cannot be copied.", Middle.GetName());
        }
        const FEntity Copy = LWorldCommandsLibrary::GetResultEntity(Editor.GetShownWorld(), *Copied);
        const float Angle = 2.0f * LMathLibrary::Pi * static_cast<float>(Index) / static_cast<float>(Count);
        Copy.SetWorldPlace(
            Places[Index], FQuat::FromAxisAngle(FVector::Up(), Angle) * Rotation);
        Editor.RunCommand("view.snapToFloor");
    }
    Editor.Select(Middle);
    return FCommandResult(FString::Format("Made a ring of {} around '{}'.", Count, Middle.GetName()));
}
```

Read it from the top:

- The constructor registers a **panel** and a **command**. The command has a shortcut and a place in the **Entity** menu. The search in the top bar finds it too.
- `Draw` runs in each frame while the panel shows. `LUILibrary::Button` draws a button, and is true when you click it. The button runs the command, so a click, the menu and the keys all do the same.
- `AddViewShapes` shows in the Viewport where the copies go.
- `RegisterEditCommand` is for a command that changes the scene. It runs only while the game does not play.
- `bUndoable` makes one undo step of all that the command does. `MakeRing` changes the scene with other commands, such as `entity.duplicate`, and they join that step.

3. Save the scene, then press `Ctrl Alt R`.

## 3. Use it

1. Select an entity in the scene, such as a crate or a pillar.
2. Select **Window > Ring**. The panel opens, and orange dots show the ring in the Viewport.
3. Drag **Radius** and **Copies**. The dots follow.
4. Click **Make the Ring**. Each copy stands on the ground below it and turns with the ring.
5. Press `Ctrl Z`. The whole ring is gone. Press `Ctrl Y` to bring it back.

![Orange dots around a crate show where the copies go, with the Ring panel in front](Images/Guide-Ring.png)

6. Close the panel. Select another entity and press `Ctrl Alt O`. The command works without the panel.

> [!TIP]
> Your command runs in scripts too: `island.ring`. [Guide 12](12-AutomatingTheEditor.md) shows how.

## Result

The Editor has a tool that only your project has. With an editor module, you can also add [a mode with a brush](../Technical/Editor.md#add-a-mode). [Tool Panels](../Technical/ToolUI.md) lists all the widgets.

## Next

[Guide 25: Adding a Picture Effect](25-AddingAPictureEffect.md)
