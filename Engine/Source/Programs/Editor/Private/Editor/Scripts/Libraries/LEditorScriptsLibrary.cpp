#include "Editor/Scripts/Libraries/LEditorScriptsLibrary.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Application/Types/FPictureRequest.h"
#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Subsystems/SAudioSubsystem.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Json/Libraries/LJsonWriterLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/DetailsPanel/Libraries/LDetailsLibrary.h"
#include "Editor/MainWindow/Libraries/LMainWindowLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "Editor/ProjectSettingsPanel/Types/FProjectSettingsData.h"
#include "Editor/Scripts/Libraries/LScriptWidgetsLibrary.h"
#include "Editor/Scripts/Tools/MScriptsTool.h"
#include "Editor/Tasks/Libraries/LEditorTasksLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Platform/Libraries/LPlatformPathsLibrary.h"
#include "Platform/Objects/MWindow.h"
#include "Rendering/Objects/MRenderer.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogEditorScripts = FLogCategory("EditorScripts");

/** The seconds a line waits for the open documents to load; past them it fails */
static constexpr int32 MaxLoadSeconds = 60;

/** The seconds a line waits for the background tasks to end; past them the line that asked fails */
static constexpr int32 MaxTaskSeconds = 1800;

/** The most seconds that script.expect waits until something is so */
static constexpr int32 MaxExpectSeconds = 600;

void LEditorScriptsLibrary::RegisterCommands(MEditorTool& Tool, MEditor& Editor)
{
    FCommandDesc RunCommand("script.run", "Script: Run a Command File");
    RunCommand.Category = "Script";
    RunCommand.Description = "Runs a text file of console lines, one a frame, each once the scene has loaded. Lines that "
                             "start with # are comments.";
    RunCommand.Inputs.Add(FCommandInput::MakeRequired("file", "path", ""));
    RunCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunFile(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(RunCommand));

    FCommandDesc WaitCommand("script.wait", "Script: Wait");
    WaitCommand.Category = "Script";
    WaitCommand.Description =
        "Waits before the next command: a number of frames, such as for an effect to settle, --seconds for what a clock "
        "starts, such as a save, or --tasks until every background task, such as a build, has ended. A line of a command "
        "file fails when a task it waited for failed.";
    WaitCommand.bReadsOnly = true;
    WaitCommand.Inputs.Add(FCommandInput::MakeOptional("frames", "number", "The frames to wait"));
    WaitCommand.Inputs.Add(FCommandInput::MakeOptional("seconds", "number", "The seconds to wait"));
    WaitCommand.Inputs.Add(FCommandInput::MakeOptional("tasks", "bool", "Wait until every background task has ended"));
    WaitCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunWait(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(WaitCommand));

    FCommandDesc KeyCommand("script.key", "Script: Press a Key");
    KeyCommand.Category = "Script";
    KeyCommand.Description = "Presses a key and lets go, as a hand would, through the window's events; with --down it stays "
                             "held until a command with --up lets go, or until the command file or the request of an AI program ends.";
    KeyCommand.Inputs.Add(FCommandInput::MakeRequired("key", "text", "The key, such as W, Space, Enter, Shift or Ctrl Shift N"));
    KeyCommand.Inputs.Add(FCommandInput::MakeOptional("down", "bool", "Only press it, and hold it"));
    KeyCommand.Inputs.Add(FCommandInput::MakeOptional("up", "bool", "Only let go of it"));
    KeyCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunKey(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(KeyCommand));

    FCommandDesc TypeCommand("script.type", "Script: Type Text");
    TypeCommand.Category = "Script";
    TypeCommand.Description =
        "Types text, as a hand would, through the window's events, into the field being edited.";
    TypeCommand.Inputs.Add(FCommandInput::MakeRequired("text", "text", ""));
    TypeCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunType(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(TypeCommand));

    FCommandDesc DropCommand("script.drop", "Script: Drop a File");
    DropCommand.Category = "Script";
    DropCommand.Description = "Drops a file on the window, as a hand would from the file manager.";
    DropCommand.Inputs.Add(FCommandInput::MakeRequired("file", "path", "A relative path starts at the running command file"));
    DropCommand.Run = [&Editor](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString File = FindReference(Editor, Arguments.GetArgument("file"));
        Editor.GetApplication().GetSubsystem<MWindow>().QueueDrop(File);
        return FCommandResult(FString::Format("Dropped {}.", File));
    };
    Tool.RegisterCommand(MoveTemp(DropCommand));

    FCommandDesc MouseCommand("script.mouse", "Script: Use the Mouse");
    MouseCommand.Category = "Script";
    MouseCommand.Description =
        "Moves the mouse over a panel and clicks, as a hand would: left, right, middle or double, or only down, up or move "
        "for a drag over several lines, with --button for another one than the left; with --wheel it turns the wheel "
        "there. Keys held with script.key --down count.";
    MouseCommand.Inputs.Add(FCommandInput::MakeOptional("on", "widget", "The name of what to click, or its type and its name, such as Button/Tidy. "
        "In a graph: a node such as wait, GraphField/wait.Seconds, GraphInput/wait.Execute, or GraphOutput/wait.Exit"));
    MouseCommand.Inputs.Add(FCommandInput::MakeOptional("at", "x,y", "Points from the panel's top left corner, such as 120,60; with --on, from its middle"));
    MouseCommand.Inputs.Add(FCommandInput::MakeOptional("panel", "panel id", "left out: from the window's corner"));
    MouseCommand.Inputs.Add(
        FCommandInput::MakeOptional("do", "left | right | middle | double | down | up | move", "left out: left"));
    MouseCommand.Inputs.Add(FCommandInput::MakeOptional("button", "left | right | middle", "The button of down, up and double; left out: left"));
    MouseCommand.Inputs.Add(FCommandInput::MakeOptional(
        "wheel", "number", "Notches to turn the wheel in place of a click, such as -3 toward the user"));
    MouseCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunMouse(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(MouseCommand));

    RegisterExpect(Tool, Editor);

    FCommandDesc ScreenshotCommand("capture.screenshot", "Capture Screenshot");
    ScreenshotCommand.Category = "Capture";
    ScreenshotCommand.Description =
        "Saves a picture of the viewport, of another panel, or of the whole window with --panel=window, to a PNG file; "
        "left out, the file goes in the user's Screenshots folder. With --matches it fails unless the picture looks like "
        "a stored one, and with --area it saves only that part.";
    ScreenshotCommand.Shortcut = "F9";
    ScreenshotCommand.Inputs.Add(
        FCommandInput::MakeOptional("file", "path", "left out: Screenshots/<Project> <time>.png"));
    ScreenshotCommand.Inputs.Add(FCommandInput::MakeOptional("panel", "panel id | window", "left out: the viewport"));
    ScreenshotCommand.Inputs.Add(FCommandInput::MakeOptional(
        "matches", "path", "A stored picture; a relative path starts at the running command file"));
    ScreenshotCommand.Inputs.Add(FCommandInput::MakeOptional(
        "area", "x,y,width,height", "In pixels from the corner of the panel or window; left out: all of it"));
    ScreenshotCommand.Inputs.Add(FCommandInput::MakeOptional(
        "around", "widgets", "In place of --area: the names of what the picture has to hold, as script.mouse takes them, with commas between them"));
    ScreenshotCommand.Inputs.Add(FCommandInput::MakeOptional("margin", "number", "The pixels to leave free around them; left out: 24"));
    ScreenshotCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunScreenshot(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(ScreenshotCommand));

    FCommandDesc PictureCommand("capture.picture", "Look at the Editor");
    PictureCommand.Category = "Capture";
    PictureCommand.Description =
        "Gives an AI program a picture of the viewport, which shows the game while it plays, of another panel, or of the "
        "whole window with --panel=window. It saves no file: capture.screenshot does.";
    PictureCommand.Inputs.Add(FCommandInput::MakeOptional("panel", "panel id | window", "left out: the viewport"));
    PictureCommand.Inputs.Add(FCommandInput::MakeOptional(
        "area", "x,y,width,height", "In pixels from the corner of the panel or window; left out: all of it"));
    PictureCommand.Inputs.Add(FCommandInput::MakeOptional(
        "size", "number", "The most pixels of the longer side, from 64 to 4096; a larger picture is made smaller. Left out: 1024"));
    PictureCommand.bReadsOnly = true;
    PictureCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunPicture(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(PictureCommand));
}

void LEditorScriptsLibrary::RegisterExpect(MEditorTool& Tool, MEditor& Editor)
{
    FCommandDesc ExpectCommand("script.expect", "Script: Check a Condition");
    ExpectCommand.Category = "Script";
    ExpectCommand.Description =
        "Fails unless the open scene has an entity of that name, a menu of the main window has an item of that name, that "
        "entity is selected, a setting or a property holds that value, the Content Browser has that asset selected, that document or panel is in front, the panels "
        "show, the game plays, an input action fires, a sound plays, debug drawing is on, frames wait for the display, Project Settings lists that section, or that playing entity "
        "moved; with --missing, unless it is not: a check that the lines before it did what they should. With --within it "
        "waits until it is so, up to that many seconds.";
    TArray<FCommandInput>& Inputs = ExpectCommand.Inputs;
    Inputs.Add(FCommandInput::MakeOptional("entity", "entity", "The entity's name or #number"));
    Inputs.Add(FCommandInput::MakeOptional("path", "property", "With --entity: a property such as Transform.Local.Location, or one number of it, such as Transform.Local.Location.Z; "
        "with --asset: an import setting such as Scale"));
    Inputs.Add(FCommandInput::MakeOptional("setting", "setting", "A setting by its name, such as editor.SnapLocation"));
    Inputs.Add(FCommandInput::MakeOptional(
        "value", "value", "With --path or --setting: what it holds, such as [0, 150, 0]"));
    Inputs.Add(FCommandInput::MakeOptional("above", "number", "With --path or --setting, in place of --value: a number that it is above"));
    Inputs.Add(FCommandInput::MakeOptional("below", "number", "With --path or --setting, in place of --value: a number that it is below"));
    Inputs.Add(FCommandInput::MakeOptional("within", "number", "The seconds to wait until it is so, up to 600; left out, it is so now"));
    Inputs.Add(FCommandInput::MakeOptional("menu", "text",
        "File, Edit, Entity, Window, Help, Build, Play, Details or Content for its More menu, ContentFilter for the "
        "Content Browser's filter, Outliner or Viewport for the selection's right-click menu, or ViewportGround for empty "
        "ground's"));
    Inputs.Add(FCommandInput::MakeOptional("item", "text", "The item's label in --menu, such as Save All"));
    Inputs.Add(FCommandInput::MakeOptional(
        "browsed", "asset", "An asset the Content Browser has selected, such as Meshes/CellCard"));
    Inputs.Add(FCommandInput::MakeOptional("asset", "asset", "An asset the project has, such as Meshes/CellCard"));
    Inputs.Add(FCommandInput::MakeOptional("holds", "text", "With --asset: text that its file has, such as bConsume = true"));
    Inputs.Add(FCommandInput::MakeOptional(
        "document", "text", "The name of the scene or prefab in front, such as CrateStack"));
    Inputs.Add(FCommandInput::MakeOptional(
        "selected", "entity", "An entity of the open scene that is selected, by name or #number"));
    Inputs.Add(FCommandInput::MakeOptional(
        "front", "panel id", "A panel that is open and in front of its dock, such as Scene.History"));
    Inputs.Add(FCommandInput::MakeOptional("panels", "bool", "Expect the panels shown; with --missing, hidden"));
    Inputs.Add(FCommandInput::MakeOptional("playing", "bool", "Expect the game or a simulation playing; with --missing, stopped"));
    Inputs.Add(FCommandInput::MakeOptional("action", "text", "While playing: an input action of the game that fires in this frame, such as Fire"));
    Inputs.Add(FCommandInput::MakeOptional("sound", "bool", "Expect a sound playing; with --missing, none"));
    Inputs.Add(FCommandInput::MakeOptional("drawing", "text", "Debug drawing or a view mode that is on, such as lights or clusters"));
    Inputs.Add(FCommandInput::MakeOptional("vsync", "bool", "Expect frames to wait for the display; with --missing, not"));
    Inputs.Add(FCommandInput::MakeOptional("section", "text",
        "A section of Project Settings as Group/Name, such as Project/Rendering; with --index, at that place"));
    Inputs.Add(FCommandInput::MakeOptional(
        "moved", "bool", "With --entity, while playing: expect it to stand elsewhere than in the scene"));
    Inputs.Add(FCommandInput::MakeOptional("missing", "bool", "Expect no such entity or item"));
    Inputs.Add(FCommandInput::MakeOptional("disabled", "bool", "Expect the item greyed; left out, it can be chosen"));
    Inputs.Add(FCommandInput::MakeOptional("key", "text", "The keys the item shows, such as Ctrl S"));
    Inputs.Add(FCommandInput::MakeOptional(
        "index", "number", "The item's place in --menu from 0, separators and submenus counted"));
    ExpectCommand.bReadsOnly = true;
    ExpectCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return RunExpect(Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(ExpectCommand));
}

TResult<FCommandResult> LEditorScriptsLibrary::ExpectImport(MEditor& Editor, const FCommandArguments& Arguments)
{
    const TResult<FAssetEntry> Entry =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(Arguments.GetArgument("asset"));
    ENGINE_RETURN_IF_ERROR(Entry);
    FAssetMeta Meta = LAssetFileLibrary::LoadMetaOf(Entry->File);
    const FImportSettings Import = LAssetFileLibrary::FindImport(Meta);
    const FString& Path = Arguments.GetArgument("path");
    const FPropertyInfo* const Property = Import.Struct != nullptr ? LReflectionLibrary::FindProperty(*Import.Struct, Path) : nullptr;
    if (Property == nullptr)
    {
        return MakeError("{} has no import setting '{}'.", Arguments.GetArgument("asset"), Path);
    }
    const FString Held = LPropertyTextLibrary::WriteValue(*Property, Property->GetAddress(Import.Values));
    const FString Wanted = Arguments.GetArgumentOr("value", "");
    if (Held != Wanted)
    {
        return MakeError("Expected the import setting {} to be {}, but it is {}.", Path, Wanted, Held);
    }
    return FCommandResult(FString::Format("{} is {}.", Path, Held));
}

TResult<FCommandResult> LEditorScriptsLibrary::RunFile(MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& File = Arguments.GetArgument("file");
    ENGINE_RETURN_IF_ERROR(Start(Editor, File, false, {}));
    return FCommandResult(FString::Format("Running '{}'.", File));
}

TResult<FCommandResult> LEditorScriptsLibrary::RunWait(MEditor& Editor, const FCommandArguments& Arguments)
{
    const bool bTasks = Arguments.IsOn("tasks");
    const FString* const FramesText = Arguments.FindArgument("frames");
    const FString* const SecondsText = Arguments.FindArgument("seconds");
    if (FramesText == nullptr && SecondsText == nullptr && !bTasks)
    {
        return MakeError("script.wait needs --frames=<n>, --seconds=<n> or --tasks.");
    }
    TArray<FString> Waits;
    int32 Frames = 0;
    if (FramesText != nullptr)
    {
        const TOptional<int32> Count = FramesText->ToInt32();
        if (!Count.IsSet() || Count.GetValue() < 0)
        {
            return MakeError("--frames takes a whole number of frames, 0 or more, not '{}'.", *FramesText);
        }
        Frames = Count.GetValue();
        Waits.Add(FString::FormatCount(Frames, "frame", "frames"));
    }
    double Seconds = 0.0;
    if (SecondsText != nullptr)
    {
        Seconds = SecondsText->View().ToDouble().GetValue();
        if (Seconds < 0.0)
        {
            return MakeError("--seconds takes a number of seconds, 0 or more, not '{}'.", *SecondsText);
        }
        Waits.Add(FString::Format("{} s", Seconds));
    }
    if (bTasks)
    {
        Waits.Add(FString::FormatCount(LEditorTasksLibrary::GetTasks(Editor).Num(), "background task", "background tasks"));
    }

    // The frames first, then the clock, then the tasks
    FCommandResult Result;
    Result.Later = [&Editor, Frames, Seconds, bTasks, Start = uint64(0), Done = FString::Format("Waited for {}.", FString::Join(Waits, " and "))]() mutable
        -> TOptional<TResult<FCommandResult>>
    {
        if (Frames > 0)
        {
            --Frames;
            return {};
        }
        Start = Start == 0 ? LSystemLibrary::GetMonotonicNanoseconds() : Start;
        const double Waited = LSystemLibrary::GetSecondsSince(Start);
        const bool bTasksLeft = bTasks && !LEditorTasksLibrary::GetTasks(Editor).IsEmpty();
        if (bTasksLeft && Waited >= Seconds + MaxTaskSeconds)
        {
            return TResult<FCommandResult>(MakeError("Background tasks still run after {} s.", MaxTaskSeconds));
        }
        if (bTasksLeft || Waited < Seconds)
        {
            return {};
        }
        return TResult<FCommandResult>(FCommandResult(Done));
    };
    return Result;
}

TResult<FCommandResult> LEditorScriptsLibrary::RunKey(MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& Key = Arguments.GetArgument("key");
    MWindow& Window = Editor.GetApplication().GetSubsystem<MWindow>();
    const bool bDown = Arguments.IsOn("down");
    const bool bUp = Arguments.IsOn("up");
    if (bDown && bUp)
    {
        return MakeError("script.key takes --down or --up, not both; with neither it presses and lets go.");
    }
    // Ctrl, Shift and Alt in front are held with the key, written as the menus show them
    TArray<FString> Keys;
    FStringView Last = Key;
    for (bool bFound = true; bFound;)
    {
        bFound = false;
        for (const FStringView Held : {FStringView("Ctrl "), FStringView("Shift "), FStringView("Alt ")})
        {
            if (Last.StartsWith(Held))
            {
                Keys.Add(FString::Format("Left {}", Held.TrimStartAndEnd()));
                Last = Last.Mid(Held.Len());
                bFound = true;
            }
        }
    }
    // The platform has other names for some keys than the menus
    static constexpr struct
    {
        FStringView Shown;
        FStringView Platform;
    } Names[] = {{"Ctrl", "Left Ctrl"}, {"Shift", "Left Shift"},
        {"Alt", "Left Alt"}, {"Esc", "Escape"}, {"Del", "Delete"}, {"Enter", "Return"}};
    for (const auto& Name : Names)
    {
        Last = Last == Name.Shown ? Name.Platform : Last;
    }
    Keys.Add(FString(Last));
    for (int32 Index = 0; Index < Keys.Num() && !bUp; ++Index)
    {
        ENGINE_RETURN_IF_ERROR(Window.QueueKey(Keys[Index], true));
    }
    for (int32 Index = Keys.Num() - 1; Index >= 0 && !bDown; --Index)
    {
        ENGINE_RETURN_IF_ERROR(Window.QueueKey(Keys[Index], false));
    }
    const FStringView Done = bDown ? "Holding" : (bUp ? "Let go of" : "Pressed");
    return FCommandResult(FString::Format("{} {}.", Done, Key));
}

TResult<FCommandResult> LEditorScriptsLibrary::RunType(MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& Text = Arguments.GetArgument("text");
    Editor.GetApplication().GetSubsystem<MWindow>().QueueText(Text);
    return FCommandResult(FString::Format("Typed '{}'.", Text));
}

TResult<FCommandResult> LEditorScriptsLibrary::RunMouse(MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString* const On = Arguments.FindArgument("on");
    FVector2 Place;
    if (const FString* const At = Arguments.FindArgument("at"); At != nullptr || On == nullptr)
    {
        const TArray<FString> Numbers = FString(Arguments.GetArgumentOr("at", "")).Split(",", true);
        const TOptional<double> X = Numbers.Num() == 2 ? Numbers[0].View().TrimStartAndEnd().ToDouble() : TOptional<double>();
        const TOptional<double> Y = Numbers.Num() == 2 ? Numbers[1].View().TrimStartAndEnd().ToDouble() : TOptional<double>();
        if (!X.IsSet() || !Y.IsSet())
        {
            return MakeError("--at takes two numbers, such as --at=120,60, not '{}'.", Arguments.GetArgumentOr("at", ""));
        }
        Place = FVector2(static_cast<float>(X.GetValue()), static_cast<float>(Y.GetValue()));
    }
    if (On != nullptr)
    {
        return LScriptWidgetsLibrary::RunLater(Editor, [&Editor, Arguments, Place, Name = *On]() -> TResult<FCommandResult>
        {
            FVector2 Min;
            FVector2 Max;
            ENGINE_RETURN_IF_ERROR(LScriptWidgetsLibrary::Find(Editor, Name, Min, Max));
            return UseMouse(Editor, Arguments, (Min + Max) * 0.5f + Place);
        });
    }
    if (const FString* const Panel = Arguments.FindArgument("panel"))
    {
        const TOptional<FVector2> Origin = Editor.GetApplication().GetUI().FindPanelOrigin(FName::FromRuntime(*Panel));
        if (!Origin.IsSet())
        {
            return MakeError("The panel '{}' does not show.", *Panel);
        }
        Place += Origin.GetValue();
    }
    return UseMouse(Editor, Arguments, Place);
}

TResult<FCommandResult> LEditorScriptsLibrary::UseMouse(MEditor& Editor, const FCommandArguments& Arguments, FVector2 Place)
{
    MUIContext& UI = Editor.GetApplication().GetUI();

    // Buttons go through the window, so the mouse is placed a frame earlier
    MWindow& Window = Editor.GetApplication().GetSubsystem<MWindow>();
    if (const FString* const Wheel = Arguments.FindArgument("wheel"))
    {
        const TOptional<double> Notches = Wheel->View().ToDouble();
        if (!Notches.IsSet())
        {
            return MakeError("--wheel takes a number of notches, such as -3, not '{}'.", *Wheel);
        }
        UI.AddMousePosition(Place);
        Window.QueueMouseWheel(static_cast<float>(Notches.GetValue()));
        return FCommandResult(FString::Format("Wheel {} at {:.0f}, {:.0f}.", *Wheel, Place.X, Place.Y));
    }
    const FString What = Arguments.GetArgumentOr("do", "left");
    const bool bNamesButton = What == "left" || What == "right" || What == "middle";
    const FString Name = bNamesButton ? What : FString(Arguments.GetArgumentOr("button", "left"));
    const int32 Clicks = What == "double" ? 2 : (bNamesButton ? 1 : 0);
    if (Clicks == 0 && What != "down" && What != "up" && What != "move")
    {
        return MakeError("--do takes left, right, middle, double, down, up or move, not '{}'.", What);
    }
    if (Name != "left" && Name != "right" && Name != "middle")
    {
        return MakeError("--button takes left, right or middle, not '{}'.", Name);
    }
    const EMouseButton Button = Name == "right" ? EMouseButton::Right : (Name == "middle" ? EMouseButton::Middle : EMouseButton::Left);
    UI.AddMousePosition(Place);

    // While the view holds the mouse to turn or move, only the way it went counts
    if (Window.IsHoldingMouse())
    {
        Window.QueueMouseMotion(Place - GetData(Editor).MousePlace);
    }
    GetData(Editor).MousePlace = Place;
    for (int32 Index = 0; Index < Clicks; ++Index)
    {
        Window.QueueMouseButton(Button, true);
        Window.QueueMouseButton(Button, false);
    }
    if (What == "down" || What == "up")
    {
        Window.QueueMouseButton(Button, What == "down");
    }
    return FCommandResult(FString::Format("Mouse {} at {:.0f}, {:.0f}.", What, Place.X, Place.Y));
}

TResult<FCommandResult> LEditorScriptsLibrary::RunScreenshot(MEditor& Editor, const FCommandArguments& Arguments)
{
    TResult<FPictureRequest> Read = ReadPicture(Arguments);
    ENGINE_RETURN_IF_ERROR(Read);
    FPictureRequest Request = Read.StealValue();
    if (const FString* const Matches = Arguments.FindArgument("matches"))
    {
        Request.Reference = FindReference(Editor, *Matches);
    }
    if (const FString* const File = Arguments.FindArgument("file"))
    {
        Request.Path = *File;
    }
    else
    {
        TResult<FString> Path = MakePicturePath(Editor);
        ENGINE_RETURN_IF_ERROR(Path);
        Request.Path = Path.StealValue();
    }
    const FString* const Around = Arguments.FindArgument("around");
    if (Around == nullptr)
    {
        return SavePicture(Editor, Request);
    }
    const TOptional<double> Margin = FString(Arguments.GetArgumentOr("margin", "24")).View().ToDouble();
    if (!Margin.IsSet())
    {
        return MakeError("--margin takes a number of pixels, not '{}'.", Arguments.GetArgument("margin"));
    }
    return LScriptWidgetsLibrary::RunLater(Editor, [&Editor, Request, Names = *Around, Space = static_cast<float>(*Margin)]() mutable -> TResult<FCommandResult>
    {
        FVector2 Min;
        FVector2 Max;
        ENGINE_RETURN_IF_ERROR(LScriptWidgetsLibrary::FindAround(Editor, Names, Space, Min, Max));
        const TOptional<FVector2> Origin = Request.PanelId.IsEmpty() ? TOptional<FVector2>(FVector2::Zero())
                                                                     : Editor.GetApplication().GetUI().FindPanelOrigin(FName::FromRuntime(Request.PanelId));
        if (!Origin.IsSet())
        {
            return MakeError("The panel '{}' does not show.", Request.PanelId);
        }
        Request.AreaPosition = FVector2(LMathLibrary::Max(LMathLibrary::Floor(Min.X - Origin->X), 0.0f), LMathLibrary::Max(LMathLibrary::Floor(Min.Y - Origin->Y), 0.0f));
        Request.AreaSize = FVector2(LMathLibrary::Ceil(Max.X - Origin->X), LMathLibrary::Ceil(Max.Y - Origin->Y)) - Request.AreaPosition;
        return SavePicture(Editor, Request);
    });
}

TResult<FCommandResult> LEditorScriptsLibrary::RunPicture(MEditor& Editor, const FCommandArguments& Arguments)
{
    const TResult<FPictureRequest> Request = ReadPicture(Arguments);
    ENGINE_RETURN_IF_ERROR(Request);
    const TOptional<int32> Size = FString(Arguments.GetArgumentOr("size", "1024")).ToInt32();
    if (!Size.IsSet() || Size.GetValue() < 64 || Size.GetValue() > 4096)
    {
        return MakeError("--size takes a whole number from 64 to 4096, not '{}'.", Arguments.GetArgument("size"));
    }
    const TSharedPtr<TOptional<TResult<FCommandResult>>> Taken = MakeShared<TOptional<TResult<FCommandResult>>>();
    Editor.GetApplication().TakePicture(*Request, [Taken, MaxSide = Size.GetValue()](TResult<FImage> Image)
    {
        const TResult<FImage> Small = Image.IsOk() ? LImagesLibrary::Shrink(*Image, MaxSide) : Image;
        TResult<TArray<uint8>> Png = Small.IsOk() ? LImageFileLibrary::EncodePng(*Small) : TResult<TArray<uint8>>(Small.GetError());
        if (Png.IsError())
        {
            *Taken = TResult<FCommandResult>(Png.GetError());
            return;
        }
        FCommandResult Result(FString::Format("Took a picture of {} x {} pixels{}.", Small->Width, Small->Height,
            Small->Width == Image->Width ? FString() : FString::Format(", made smaller from {} x {}", Image->Width, Image->Height)));
        Result.Picture = Png.StealValue();
        *Taken = TResult<FCommandResult>(MoveTemp(Result));
    });
    FCommandResult Result;
    Result.Later = [Taken]()
    {
        return *Taken;
    };
    return Result;
}

TResult<FPictureRequest> LEditorScriptsLibrary::ReadPicture(const FCommandArguments& Arguments)
{
    FPictureRequest Request;
    const FString Panel = Arguments.GetArgumentOr("panel", FEditorPanels::Viewport.GetText());
    Request.PanelId = Panel == "window" ? FString() : Panel;
    if (const FString* const Area = Arguments.FindArgument("area"))
    {
        ENGINE_RETURN_IF_ERROR(ReadArea(*Area, Request));
    }
    return Request;
}

TResult<void> LEditorScriptsLibrary::ReadArea(const FString& Text, FPictureRequest& Request)
{
    TArray<float> Numbers;
    for (const FString& Word : Text.Split(",", true))
    {
        const TOptional<double> Number = Word.View().TrimStartAndEnd().ToDouble();
        if (!Number.IsSet() || Number.GetValue() < 0.0)
        {
            break;
        }
        Numbers.Add(static_cast<float>(Number.GetValue()));
    }
    if (Numbers.Num() != 4 || Numbers[2] < 1.0f || Numbers[3] < 1.0f)
    {
        return MakeError("--area takes a corner and a size in pixels, such as --area=0,40,640,360, not '{}'.", Text);
    }
    Request.AreaPosition = FVector2(Numbers[0], Numbers[1]);
    Request.AreaSize = FVector2(Numbers[2], Numbers[3]);
    return {};
}

TResult<void> LEditorScriptsLibrary::Start(MEditor& Editor, FStringView Path, bool bExitWhenDone, FStringView ReportPath)
{
    FEditorScriptData& Data = GetData(Editor);
    if (Data.bRunning)
    {
        return MakeError("'{}' runs already: wait for it to end before running '{}'.", Data.Path, Path);
    }
    FEditorScriptData Started;
    Started.Path = FString(Path);
    Started.ReportPath = FString(ReportPath);
    Started.RunId = Data.RunId + 1;
    Started.bExitWhenDone = bExitWhenDone;
    Data = MoveTemp(Started);
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Path);
    if (Text.IsError())
    {
        WriteReport(Data, Text.GetError().Message);
        return Text.GetError();
    }
    Data.Lines = ReadLines(Text.GetValue());
    Data.bRunning = true;
    LLogLibrary::Info(LogEditorScripts, "Running {} lines of '{}'.", Data.Lines.Num(), Path);
    return {};
}

TResult<TArray<FMenuItem>> LEditorScriptsLibrary::BuildMenu(MEditor& Editor, FStringView Name)
{
    if (Name.Equals("Details", ECaseSensitivity::Insensitive))
    {
        return LDetailsLibrary::BuildMoreMenu(Editor);
    }
    if (Name.Equals("Content", ECaseSensitivity::Insensitive))
    {
        return LContentBrowserLibrary::BuildMoreMenu(FContentBrowserData(), Editor);
    }
    if (Name.Equals("ContentFilter", ECaseSensitivity::Insensitive))
    {
        return LContentBrowserLibrary::BuildFilterMenu(FContentBrowserData(), Editor);
    }
    if (Name.Equals("OutlinerMore", ECaseSensitivity::Insensitive))
    {
        return LOutlinerLibrary::BuildMoreMenu(FOutlinerData());
    }
    if (Name.Equals("OutlinerFilter", ECaseSensitivity::Insensitive))
    {
        const FOutlinerData Data;
        return LOutlinerLibrary::BuildFilterMenu(Data, Editor, LOutlinerLibrary::GatherList(Data, Editor, false));
    }
    if (Name.Equals("Outliner", ECaseSensitivity::Insensitive) || Name.Equals("Viewport", ECaseSensitivity::Insensitive))
    {
        // The right-click menu of the selection, as a fresh panel would build it
        if (!Editor.GetSelection().IsValid())
        {
            return MakeError("The {} menu needs a selection: select an entity first.", Name);
        }
        if (Name.Equals("Outliner", ECaseSensitivity::Insensitive))
        {
            FOutlinerData Data;
            return LOutlinerLibrary::BuildEntityMenu(Data, Editor, Editor.GetSelection());
        }
        FViewportData Data;
        Data.bContextOnEntity = true;
        return LViewportMenusLibrary::BuildContextMenu(Data, Editor);
    }
    if (Name.Equals("ViewportGround", ECaseSensitivity::Insensitive))
    {
        return LViewportMenusLibrary::BuildContextMenu(FViewportData(), Editor);
    }
    return LMainWindowLibrary::BuildMenuByName(Editor, Name);
}

TResult<FCommandResult> LEditorScriptsLibrary::RunExpect(MEditor& Editor, const FCommandArguments& Arguments)
{
    TResult<FCommandResult> Now = Expect(Editor, Arguments);
    const FString* const Within = Arguments.FindArgument("within");
    if (Now.IsOk() || Within == nullptr)
    {
        return Now;
    }
    const double Seconds = Within->View().ToDouble().GetValue();
    if (Seconds < 0.0 || Seconds > MaxExpectSeconds)
    {
        return MakeError("--within takes a number of seconds from 0 to {}, not '{}'.", MaxExpectSeconds, *Within);
    }
    FCommandResult Result;
    Result.Later = [&Editor, Arguments, Seconds, Start = LSystemLibrary::GetMonotonicNanoseconds()]() -> TOptional<TResult<FCommandResult>>
    {
        TResult<FCommandResult> Again = Expect(Editor, Arguments);
        const double Waited = LSystemLibrary::GetSecondsSince(Start);
        if (Again.IsOk())
        {
            Again->Message += FString::Format(" It took {:.1f} s.", Waited);
            return Again;
        }
        if (Waited < Seconds)
        {
            return {};
        }
        return TResult<FCommandResult>(MakeError("{} That was after {} s.", Again.GetError().Message, Seconds));
    };
    return Result;
}

TResult<FCommandResult> LEditorScriptsLibrary::CheckValue(FStringView What, const FString& Held, const FCommandArguments& Arguments)
{
    const FString* const Above = Arguments.FindArgument("above");
    const FString* const Below = Arguments.FindArgument("below");
    const bool bMissing = Arguments.IsOn("missing");
    FString Wanted = Arguments.GetArgumentOr("value", "");
    bool bMet = Held == Wanted;
    if (Above != nullptr || Below != nullptr)
    {
        const TOptional<double> Number = Held.View().ToDouble();
        if (!Number.IsSet())
        {
            return MakeError("{} is {}, which is not a number. Name one number of it, such as with .X at the end.", What, Held);
        }
        bMet = (Above == nullptr || Number.GetValue() > Above->View().ToDouble().GetValue())
            && (Below == nullptr || Number.GetValue() < Below->View().ToDouble().GetValue());
        Wanted = FString::Format("{}{}{}", Above != nullptr ? FString::Format("above {}", *Above) : FString(),
            Above != nullptr && Below != nullptr ? " and " : "", Below != nullptr ? FString::Format("below {}", *Below) : FString());
    }
    if (bMet == bMissing)
    {
        return MakeError("Expected {} {}to be {}, but it is {}.", What, bMissing ? "not " : "", Wanted, Held);
    }
    return FCommandResult(FString::Format("{} is {}.", What, Held));
}

TResult<FString> LEditorScriptsLibrary::ReadValue(MEditor& Editor, FEntity Entity, const FString& Path)
{
    const MComponentRegistry& Types = Editor.GetApplication().GetComponentTypes();
    const TResult<FPropertyTarget> Target = LEntityPropertiesLibrary::Find(Types, Entity, Path);
    if (Target.IsOk())
    {
        return LPropertyTextLibrary::WriteValue(*Target->Property, Target->Property->GetAddress(Target->Object));
    }

    // One number of a place, a size or a color
    static constexpr FStringView Parts[] = {".X", ".Y", ".Z", ".W"};
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const TResult<FPropertyTarget> Whole = Path.EndsWith(Parts[Index])
            ? LEntityPropertiesLibrary::Find(Types, Entity, Path.View().LeftChop(2)) : TResult<FPropertyTarget>(Target.GetError());
        if (Whole.IsOk())
        {
            const FString List = LPropertyTextLibrary::WriteValue(*Whole->Property, Whole->Property->GetAddress(Whole->Object));
            const TArray<FString> Numbers = List.Replace("[", "").Replace("]", "").Split(",", true);
            if (List.StartsWith("[") && Numbers.IsValidIndex(Index))
            {
                return FString(Numbers[Index].TrimStartAndEnd());
            }
        }
    }
    return Target.GetError();
}

TResult<FCommandResult> LEditorScriptsLibrary::Expect(MEditor& Editor, const FCommandArguments& Arguments)
{
    // What to look for: an entity of the open scene, or an item of a menu
    FString What;
    bool bFound = false;
    if (Arguments.IsOn("moved"))
    {
        // The playing copy of the entity stands elsewhere than the scene's own
        const FString* const Reference = Arguments.FindArgument("entity");
        if (Reference == nullptr)
        {
            return MakeError("script.expect --moved needs --entity, such as --entity=Camera --moved.");
        }
        if (!Editor.IsPlaying())
        {
            return MakeError("script.expect --moved works only while the game plays.");
        }
        const TResult<FEntity> Edited = LWorldCommandsLibrary::FindEntity(MTransactions::FromCommands(Editor.GetCommands()).GetWorld(), *Reference);
        ENGINE_RETURN_IF_ERROR(Edited);
        const TResult<FEntity> Played = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), *Reference);
        ENGINE_RETURN_IF_ERROR(Played);
        const CTransformComponent* const EditedPlace = Edited->FindComponent<CTransformComponent>();
        const CTransformComponent* const PlayedPlace = Played->FindComponent<CTransformComponent>();
        const bool bMoved = EditedPlace != nullptr && PlayedPlace != nullptr && !EditedPlace->Local.Location.Equals(PlayedPlace->Local.Location);
        const FString Now = FString::Format("'{}' {} from its place in the scene.", *Reference, bMoved ? "moved" : "did not move");
        return bMoved == Arguments.IsOn("missing") ? TResult<FCommandResult>(MakeError("{}", Now)) : FCommandResult(Now);
    }
    else if (const FString* const Menu = Arguments.FindArgument("menu"))
    {
        const FString* const Item = Arguments.FindArgument("item");
        if (Item == nullptr)
        {
            return MakeError("script.expect --menu needs --item, such as --menu=File --item=Save All.");
        }
        const TResult<TArray<FMenuItem>> Items = BuildMenu(Editor, *Menu);
        ENGINE_RETURN_IF_ERROR(Items);
        What = FString::Format("item '{}' in {}", *Item, *Menu);
        const FMenuItem* Found = nullptr;
        int32 FoundIndex = 0;
        for (int32 Index = 0; Index < Items->Num() && Found == nullptr; ++Index)
        {
            Found = (*Items)[Index].Label == *Item ? &(*Items)[Index] : nullptr;
            FoundIndex = Index;
        }
        bFound = Found != nullptr;

        // A found item also has to be greyed or not, and show the keys, as asked
        if (Found != nullptr && !Arguments.IsOn("missing"))
        {
            const bool bDisabled = Arguments.IsOn("disabled");
            if (Found->bEnabled == bDisabled)
            {
                return MakeError("Expected the {} {}, but it is {}.", What, bDisabled ? "greyed" : "enabled",
                    Found->bEnabled ? "enabled" : "greyed");
            }
            const FString* const Key = Arguments.FindArgument("key");
            if (Key != nullptr && Found->Shortcut != *Key)
            {
                return MakeError("Expected the {} to show {}, but it shows '{}'.", What, *Key, Found->Shortcut);
            }
            const FString* const Place = Arguments.FindArgument("index");
            if (Place != nullptr && Place->ToInt32() != FoundIndex)
            {
                return MakeError("Expected the {} at {}, but it is at {}.", What, *Place, FoundIndex);
            }
        }
    }
    else if (const FString* const Name = Arguments.FindArgument("setting"))
    {
        const TOptional<FSettingInfo> Setting = Editor.GetApplication().GetSubsystem<MSettingRegistry>().FindSetting(*Name);
        return CheckValue(FString::Format("the setting {}", *Name), Setting.IsSet() ? Setting->Value : FString("no setting"), Arguments);
    }
    else if (Arguments.FindArgument("path") != nullptr && Arguments.FindArgument("asset") != nullptr)
    {
        return ExpectImport(Editor, Arguments);
    }
    else if (const FString* const Path = Arguments.FindArgument("path"))
    {
        const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), Arguments.GetArgumentOr("entity", ""));
        ENGINE_RETURN_IF_ERROR(Entity);
        const TResult<FString> Held = ReadValue(Editor, *Entity, *Path);
        ENGINE_RETURN_IF_ERROR(Held);
        return CheckValue(FString::Format("{} of '{}'", *Path, Entity->GetName()), *Held, Arguments);
    }
    else if (const FString* const Reference = Arguments.FindArgument("entity"))
    {
        What = FString::Format("entity '{}'", *Reference);
        bFound = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), *Reference).IsOk();
    }
    else if (const FString* const Chosen = Arguments.FindArgument("selected"))
    {
        const TResult<FEntity> Entity = LWorldCommandsLibrary::FindEntity(Editor.GetShownWorld(), *Chosen);
        ENGINE_RETURN_IF_ERROR(Entity);
        What = FString::Format("entity '{}' selected", *Chosen);
        bFound = Editor.IsSelected(*Entity);
    }
    else if (const FString* const Asset = Arguments.FindArgument("browsed"))
    {
        const TResult<FAssetEntry> Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(*Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        What = FString::Format("asset '{}' selected in the Content Browser", *Asset);
        bFound = Editor.IsBrowsed(Entry->Id);
    }
    else if (const FString* const Holds = Arguments.FindArgument("holds"))
    {
        const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const TResult<FAssetEntry> Entry = Registry.Resolve(Arguments.GetArgumentOr("asset", ""));
        ENGINE_RETURN_IF_ERROR(Entry);
        What = FString::Format("text '{}' in {}", *Holds, MAssetRegistry::GetDisplayName(*Entry));

        // The asset file holds its head and its data
        const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Entry->File);
        bFound = Text.IsOk() && Text->Contains(*Holds);
    }
    else if (const FString* const Known = Arguments.FindArgument("asset"))
    {
        What = FString::Format("asset '{}'", *Known);
        bFound = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(*Known).IsOk();
    }
    else if (const FString* const Document = Arguments.FindArgument("document"))
    {
        What = FString::Format("document '{}' in front", *Document);
        bFound = Editor.GetActiveFile().GetName() == *Document;
    }
    else if (const FString* const Panel = Arguments.FindArgument("front"))
    {
        What = FString::Format("panel '{}' in front", *Panel);
        bFound = Editor.GetApplication().GetUI().IsPanelInFront(FName::FromRuntime(*Panel));
    }
    else if (Arguments.IsOn("panels"))
    {
        What = FString("panels shown");
        bFound = Editor.GetApplication().GetUI().ArePanelsVisible();
    }
    else if (Arguments.IsOn("playing"))
    {
        What = FString("game playing");
        bFound = Editor.IsPlaying();
    }
    else if (const FString* const Action = Arguments.FindArgument("action"))
    {
        const SInputSubsystem& Input = Editor.GetApplication().GetSubsystem<SInputSubsystem>();
        const FInputActionId Id = Input.FindAction(*Action);
        if (!Id.IsValid())
        {
            return MakeError("The game has no input action '{}'; its actions are there only while it plays.", *Action);
        }
        What = FString::Format("input action '{}' firing", *Action);
        bFound = Input.IsActionActive(Id);
    }
    else if (Arguments.IsOn("sound"))
    {
        What = FString("sound playing");
        bFound = Editor.GetApplication().GetSubsystem<SAudioSubsystem>().GetPlayingCount() > 0;
    }
    else if (const FString* const Drawing = Arguments.FindArgument("drawing"))
    {
        const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
        if (Debug == nullptr || Debug->FindCategory(*Drawing) == nullptr)
        {
            return MakeError("No debug drawing is named '{}'. 'show' lists them.", *Drawing);
        }
        What = FString::Format("debug drawing '{}' on", *Drawing);
        bFound = Debug->IsShown(*Drawing);
    }
    else if (Arguments.IsOn("vsync"))
    {
        What = FString("vsync");
        bFound = Editor.GetApplication().GetSubsystem<MRenderer>().IsVSync();
    }
    else if (const FString* const Section = Arguments.FindArgument("section"))
    {
        What = FString::Format("Project Settings section '{}'", *Section);
        const TArray<FSettingsSectionView> Sections = LProjectSettingsLibrary::GetSections(FProjectSettingsData(), Editor);
        const FString* const Index = Arguments.FindArgument("index");
        for (int32 Place = 0; Place < Sections.Num() && !bFound; ++Place)
        {
            const bool bAtPlace = Index == nullptr || Index->ToInt32() == Place;
            bFound = bAtPlace && FString::Format("{}/{}", Sections[Place].Group, Sections[Place].Name) == *Section;
        }
    }
    else
    {
        return MakeError("script.expect needs --entity, --selected, --browsed, --asset, --document, --front, --panels, --action, --sound, --drawing, --vsync, --section, or --menu "
                         "with --item.");
    }

    const bool bMissing = Arguments.IsOn("missing");
    if (bFound && bMissing)
    {
        return MakeError("Expected no {}, but there is one.", What);
    }
    if (!bFound && !bMissing)
    {
        return MakeError("Expected the {}, but there is none.", What);
    }
    return FCommandResult(bFound ? FString::Format("The {} is there, as expected.", What)
                                 : FString::Format("There is no {}, as expected.", What));
}

void LEditorScriptsLibrary::Update(MEditor& Editor)
{
    FEditorScriptData& Data = GetData(Editor);
    if (!Data.bRunning)
    {
        return;
    }

    // The last line stays open while its command goes on, so a failure is its error
    if (Editor.GetApplication().GetConsole().IsFollowing())
    {
        return;
    }
    if (Data.bLineOpen)
    {
        CloseLine(Editor);
    }
    if (Data.NextLine >= Data.Lines.Num())
    {
        Finish(Editor);
        return;
    }

    // Each line runs on a scene that is all there, as a person sees it. A drag goes on, whatever it loads
    const FString& Line = Data.Lines[Data.NextLine];
    if (Editor.GetApplication().IsLoading() && !Editor.GetApplication().GetSubsystem<MWindow>().IsQueuedButtonHeld())
    {
        if (!HasWaited(Data, MaxLoadSeconds))
        {
            return;
        }
        ++Data.NextLine;
        Data.WaitStart = 0;
        FCommandRecord Skipped;
        Skipped.Time = static_cast<double>(LTraceLibrary::Now()) * 1.0e-9;
        Skipped.Source = EChangeSource::Tool;
        Skipped.Line = Line;
        Skipped.Result = FString::Format("Did not run: the scene still loaded after {} s.", MaxLoadSeconds);
        Skipped.bSucceeded = false;
        Data.Records.Add(MoveTemp(Skipped));
        LLogLibrary::Error(LogEditorScripts, "'{}' failed: {}", Line, Data.Records.Last().Result);
        return;
    }
    Data.WaitStart = 0;

    ++Data.NextLine;
    MConsole& Console = Editor.GetApplication().GetConsole();
    Data.ConsolePrintStart = Console.GetPrintCount();
    FCommandRecord Record;
    Record.Time = static_cast<double>(LTraceLibrary::Now()) * 1.0e-9;
    Record.Source = EChangeSource::Tool;
    Record.Line = Line;
    Data.Records.Add(MoveTemp(Record));
    Data.bLineOpen = true;
    Data.bInLine = true;
    Console.Execute(Line);
    Data.bInLine = false;
}

bool LEditorScriptsLibrary::IsRunning(const MEditor& Editor)
{
    return GetData(Editor).bRunning;
}

FEditorScriptData& LEditorScriptsLibrary::GetData(const MEditor& Editor)
{
    return Editor.GetTool<MScriptsTool>().Data;
}

TArray<FString> LEditorScriptsLibrary::ReadLines(FStringView Text)
{
    TArray<FString> Lines;
    for (const FString& Line : FString(Text).Split("\n"))
    {
        const FString Trimmed = Line.TrimStartAndEnd();
        if (!Trimmed.IsEmpty() && !Trimmed.StartsWith("#"))
        {
            Lines.Add(Trimmed);
        }
    }
    return Lines;
}

FString LEditorScriptsLibrary::FindReference(const MEditor& Editor, FStringView Path)
{
    const FEditorScriptData& Data = GetData(Editor);
    return Data.bInLine && !LPathLibrary::IsAbsolute(Path) ? LPathLibrary::Combine(LPathLibrary::GetDirectory(Data.Path), Path) : FString(Path);
}

TResult<FCommandResult> LEditorScriptsLibrary::SavePicture(MEditor& Editor, const FPictureRequest& Request)
{
    // Only a picture that a file's line asked for goes in its report
    FEditorScriptData& Data = GetData(Editor);
    const TOptional<int32> RunId = Data.bInLine ? TOptional<int32>(Data.RunId) : TOptional<int32>();
    const TSharedPtr<TOptional<TResult<FCommandResult>>> Saved = MakeShared<TOptional<TResult<FCommandResult>>>();
    Editor.GetApplication().SavePicture(Request, [&Data, Saved, Path = Request.Path, RunId](TResult<void> Result)
    {
        if (Result.IsOk() && RunId.IsSet() && RunId.GetValue() == Data.RunId)
        {
            Data.Pictures.Add(Path);
        }
        *Saved = Result.IsOk() ? TResult<FCommandResult>(FCommandResult(FString::Format("Saved a picture to '{}'.", Path)))
                               : TResult<FCommandResult>(Result.GetError());
    });
    FCommandResult Result(FString::Format("Saving a picture to '{}'.", Request.Path));
    Result.Later = [Saved]()
    {
        return *Saved;
    };
    return Result;
}

void LEditorScriptsLibrary::CloseLine(MEditor& Editor)
{
    FEditorScriptData& Data = GetData(Editor);
    const MConsole& Console = Editor.GetApplication().GetConsole();
    const TArray<FConsoleLine>& Lines = Console.GetLines();
    const int32 Printed = static_cast<int32>(
        LMathLibrary::Min(Console.GetPrintCount() - Data.ConsolePrintStart, static_cast<uint64>(Lines.Num())));

    // The output of the line, without the line itself, which the console prints as typed
    FCommandRecord& Record = Data.Records.Last();
    TArray<FString> Output;
    for (int32 Index = Lines.Num() - Printed; Index < Lines.Num(); ++Index)
    {
        if (Lines[Index].Tone == EConsoleTone::Input)
        {
            continue;
        }
        Output.Add(Lines[Index].Text);
        if (Lines[Index].Tone == EConsoleTone::Error)
        {
            Record.bSucceeded = false;
        }
    }
    Record.Result = FString::Join(Output, " ");
    Data.bLineOpen = false;
    if (!Record.bSucceeded)
    {
        LLogLibrary::Error(LogEditorScripts, "'{}' failed: {}", Record.Line, Record.Result);
    }
}

void LEditorScriptsLibrary::Finish(MEditor& Editor)
{
    FEditorScriptData& Data = GetData(Editor);
    Data.bRunning = false;
    Editor.GetApplication().GetSubsystem<MWindow>().QueueReleases();
    int32 Failed = 0;
    for (const FCommandRecord& Record : Data.Records)
    {
        Failed += Record.bSucceeded ? 0 : 1;
    }
    const FString Summary = FString::Format("Ran {} of '{}': {} failed.",
        FString::FormatCount(Data.Records.Num(), "line", "lines"), Data.Path, Failed);
    Editor.GetApplication().GetConsole().Print(Summary, Failed > 0 ? EConsoleTone::Error : EConsoleTone::Success);
    if (Failed > 0)
    {
        LLogLibrary::Error(LogEditorScripts, "{}", Summary);
    }
    else
    {
        LLogLibrary::Info(LogEditorScripts, "{}", Summary);
    }
    WriteReport(Data, {});
    if (Data.bExitWhenDone)
    {
        Editor.GetApplication().RequestExit(Failed > 0 ? 1 : 0);
    }
}

FString LEditorScriptsLibrary::MakeReport(const FEditorScriptData& Data, FStringView Error)
{
    bool bSucceeded = Error.IsEmpty();
    TArray<FString> Lines;
    for (const FCommandRecord& Record : Data.Records)
    {
        bSucceeded = bSucceeded && Record.bSucceeded;
        const FJsonField Line[] = {
            {"line", LJsonWriterLibrary::String(Record.Line)},
            {"ok", LJsonWriterLibrary::Bool(Record.bSucceeded)},
            {"message", LJsonWriterLibrary::String(Record.Result)},
        };
        Lines.Add(LJsonWriterLibrary::Object(Line));
    }
    TArray<FString> Pictures;
    for (const FString& Picture : Data.Pictures)
    {
        Pictures.Add(LJsonWriterLibrary::String(Picture));
    }
    const FJsonField Report[] = {
        {"file", LJsonWriterLibrary::String(Data.Path)},
        {"ok", LJsonWriterLibrary::Bool(bSucceeded)},
        {"lines", LJsonWriterLibrary::Array(Lines)},
        {"pictures", LJsonWriterLibrary::Array(Pictures)},
        {"error", Error.IsEmpty() ? LJsonWriterLibrary::Null() : LJsonWriterLibrary::String(Error)},
    };
    return LJsonWriterLibrary::Object(Report);
}

void LEditorScriptsLibrary::WriteReport(const FEditorScriptData& Data, FStringView Error)
{
    if (Data.ReportPath.IsEmpty())
    {
        return;
    }
    if (const TResult<void> Written = LFileSystemLibrary::WriteTextFile(Data.ReportPath, MakeReport(Data, Error) + "\n");
        Written.IsError())
    {
        LLogLibrary::Error(LogEditorScripts, "The report of '{}' cannot be written: {}", Data.Path, Written.GetError().Message);
    }
}

TResult<FString> LEditorScriptsLibrary::MakePicturePath(const MEditor& Editor)
{
    const TResult<FString> UserData = LPlatformPathsLibrary::GetUserDataDirectory("Engine");
    ENGINE_RETURN_IF_ERROR(UserData);
    return LPathLibrary::Combine(UserData.GetValue(),
        FString::Format("Screenshots/{} {} {}.png", Editor.GetProjectName(), LSystemLibrary::GetLocalFileStamp(),
            Editor.GetApplication().GetFrameCount()));
}

bool LEditorScriptsLibrary::HasWaited(FEditorScriptData& Data, double Seconds)
{
    if (Data.WaitStart == 0)
    {
        Data.WaitStart = LSystemLibrary::GetMonotonicNanoseconds();
    }
    return LSystemLibrary::GetSecondsSince(Data.WaitStart) >= Seconds;
}
