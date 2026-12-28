#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// How many sizes a snap's menu has
static constexpr int32 SizeCount = 8;

// The smallest size that a snap can have
static constexpr float SmallestSnap = 0.001f;

// What each snap is
struct FViewportSnapInfo
{
    // Its name in view.snapSize, such as "location"
    FStringView Name;

    // The setting that keeps its size
    FStringView Setting;

    // The setting's description
    FStringView Description;

    // What it does, before its size in the tooltip
    FStringView Tip;

    // The unit in words, such as " cm"
    FStringView Unit;

    // The unit on the bar, which has little room
    FStringView ShortUnit;

    // The picture on the bar
    FUIIcon Icon;

    // The size it starts with
    float Default;

    // The sizes of its menu, from the smallest
    float Sizes[SizeCount];
};

// The snaps, in the order of EViewportSnap
static constexpr FViewportSnapInfo SnapInfos[] = {
    {"location", "editor.SnapLocation", "The steps that the gizmo moves in, in centimeters", "Snap location to", " cm", "",
        EUIIcon::Grid, 1.0f, {1.0f, 5.0f, 10.0f, 16.0f, 32.0f, 50.0f, 64.0f, 100.0f}},
    {"rotation", "editor.SnapRotation", "The steps that the gizmo turns in, in degrees", "Snap rotation to", "\xC2\xB0",
        "\xC2\xB0", EUIIcon::RotateCw, 1.0f, {1.0f, 5.0f, 10.0f, 15.0f, 22.5f, 30.0f, 45.0f, 90.0f}},
    {"scale", "editor.SnapScale", "The steps that the gizmo scales in", "Snap scale to", "", "", EUIIcon::Scaling, 0.25f,
        {0.01f, 0.05f, 0.1f, 0.125f, 0.25f, 0.5f, 1.0f, 2.0f}},
};

const FViewportSnapInfo& LViewportSnapsLibrary::GetInfo(EViewportSnap Snap)
{
    return SnapInfos[static_cast<int32>(Snap)];
}

void LViewportSnapsLibrary::RegisterSettings(FViewportData& Data, MEditor& Editor)
{
    for (const EViewportSnap Snap : Snaps)
    {
        const FViewportSnapInfo& Info = GetInfo(Snap);
        FSettingDesc Size;
        Size.Name = FString(Info.Setting);
        Size.Description = FString(Info.Description);
        Size.Section = "Editor";
        Size.bPreference = true;
        Size.Min = SmallestSnap;
        Size.Units = FString(Info.Unit).TrimStartAndEnd();
        Data.SnapSizes[static_cast<int32>(Snap)] =
            Editor.GetApplication().GetSubsystem<MSettingRegistry>().Register<float>(MoveTemp(Size), float(Info.Default));
    }
}

void LViewportSnapsLibrary::UnregisterSettings(MEditor& Editor)
{
    for (const FViewportSnapInfo& Info : SnapInfos)
    {
        Editor.GetApplication().GetSubsystem<MSettingRegistry>().Unregister(Info.Setting);
    }
}

void LViewportSnapsLibrary::RegisterCommands(MEditorTool& Tool, FViewportData& Data, MEditor& Editor)
{
    FCommandDesc SizeCommand("view.snapSize", "Set Snap Size");
    SizeCommand.Category = "Viewport";
    SizeCommand.Description = "Chooses the steps that the gizmo moves, turns or scales in, and switches that snap on.";
    SizeCommand.Inputs.Add(FCommandInput::MakeRequired("snap", "location | rotation | scale", ""));
    SizeCommand.Inputs.Add(FCommandInput::MakeRequired("size", "number", "Centimeters, degrees or a scale, such as 10"));
    SizeCommand.Run = [&Data, &Editor](const FCommandArguments& Arguments)
    {
        return RunSize(Data, Editor, Arguments);
    };
    Tool.RegisterCommand(MoveTemp(SizeCommand));

    for (const bool bLarger : {false, true})
    {
        FCommandDesc StepCommand(bLarger ? "view.snapLarger" : "view.snapSmaller", bLarger ? "Larger Snap" : "Smaller Snap");
        StepCommand.Category = "Viewport";
        StepCommand.Description = FString::Format(
            "Takes the next {} step for the tool in use: location, rotation or scale.", bLarger ? "larger" : "smaller");
        StepCommand.Shortcut = bLarger ? "]" : "[";
        StepCommand.Run = [&Data, &Editor, bLarger](const FCommandArguments&) -> TResult<FCommandResult>
        {
            return RunStep(Data, Editor, bLarger);
        };
        Tool.RegisterCommand(MoveTemp(StepCommand));
    }
}

bool LViewportSnapsLibrary::IsOn(const FViewportData& Data, EViewportSnap Snap)
{
    return Data.bSnaps[static_cast<int32>(Snap)];
}

void LViewportSnapsLibrary::Toggle(FViewportData& Data, EViewportSnap Snap)
{
    bool& bOn = Data.bSnaps[static_cast<int32>(Snap)];
    bOn = !bOn;
}

float LViewportSnapsLibrary::GetSize(const FViewportData& Data, EViewportSnap Snap)
{
    // A size that is no step at all, typed in the settings, counts as the one it starts with
    const TSetting<float>& Setting = Data.SnapSizes[static_cast<int32>(Snap)];
    return Setting.IsValid() && Setting.Get() > 0.0f ? Setting.Get() : GetInfo(Snap).Default;
}

FViewportSnapView LViewportSnapsLibrary::Describe(const FViewportData& Data, EViewportSnap Snap)
{
    const FViewportSnapInfo& Info = GetInfo(Snap);
    const float Size = GetSize(Data, Snap);
    FViewportSnapView View;
    View.Id = FString::Format("Viewport.Snap.{}", Info.Name);
    View.Label = FString::Format("{}{}", Size, Info.ShortUnit);
    View.Tooltip = FString::Format("{} {}{}\nRight-click for other sizes, or press [ and ]", Info.Tip, Size, Info.Unit);
    View.Icon = Info.Icon;
    View.bOn = IsOn(Data, Snap);
    return View;
}

TArray<FMenuItem> LViewportSnapsLibrary::BuildMenu(const FViewportData& Data, MEditor& Editor, EViewportSnap Snap)
{
    const FViewportSnapInfo& Info = GetInfo(Snap);
    const float Current = GetSize(Data, Snap);
    TArray<FMenuItem> Items;
    for (const float Size : Info.Sizes)
    {
        const FString Text = FString::Format("{}", Size);
        FMenuItem Item = LMenusLibrary::Command(Editor, "view.snapSize",
            FCommandArguments().SetArgument("snap", Info.Name).SetArgument("size", Text), FString::Format("{}{}", Text, Info.Unit));
        Item.bChecked = Size == Current;
        Items.Add(MoveTemp(Item));
    }
    return Items;
}

float LViewportSnapsLibrary::GetNextSize(TArrayView<const float> Sizes, float Size, bool bLarger)
{
    float Next = Size;
    for (const float Choice : Sizes)
    {
        if (bLarger && Choice > Size)
        {
            return Choice;
        }
        Next = !bLarger && Choice < Size ? Choice : Next;
    }
    return Next;
}

TResult<FCommandResult> LViewportSnapsLibrary::RunSize(FViewportData& Data, MEditor& Editor, const FCommandArguments& Arguments)
{
    const FString& Name = Arguments.GetArgument("snap");
    const FString& Text = Arguments.GetArgument("size");
    const TOptional<double> Size = Text.View().ToDouble();
    if (!Size.IsSet() || Size.GetValue() <= 0.0)
    {
        return MakeError("A snap's size is a number above 0, not '{}'.", Text);
    }
    for (const EViewportSnap Snap : Snaps)
    {
        if (GetInfo(Snap).Name == Name)
        {
            return SetSize(Data, Editor, Snap, static_cast<float>(Size.GetValue()));
        }
    }
    return MakeError("There is no snap '{}': there are location, rotation and scale.", Name);
}

FCommandResult LViewportSnapsLibrary::RunStep(FViewportData& Data, MEditor& Editor, bool bLarger)
{
    const EViewportSnap Snap = Data.Tool == EViewportTool::Rotate ? EViewportSnap::Rotation
        : Data.Tool == EViewportTool::Scale                       ? EViewportSnap::Scale
                                                                  : EViewportSnap::Location;
    return SetSize(Data, Editor, Snap, GetNextSize(GetInfo(Snap).Sizes, GetSize(Data, Snap), bLarger));
}

FCommandResult LViewportSnapsLibrary::SetSize(FViewportData& Data, MEditor& Editor, EViewportSnap Snap, float Size)
{
    const FViewportSnapInfo& Info = GetInfo(Snap);
    if (Size != GetSize(Data, Snap))
    {
        Editor.GetApplication().SetUserSetting(Info.Setting, FString::Format("{}", Size));
    }
    Data.bSnaps[static_cast<int32>(Snap)] = true;
    return FCommandResult(FString::Format("{} {}{}.", Info.Tip, Size, Info.Unit));
}
