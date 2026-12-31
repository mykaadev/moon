#include "Application/Console/Libraries/LEngineCommandsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Rendering/Objects/MRenderer.h"
#include "World/Components/CCameraComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Types/FWorldDebugSettings.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

void LEngineCommandsLibrary::Register(MApplication& Application)
{
    MCommandRegistry& Commands = Application.GetRegistries().GetRegistry<MCommandRegistry>();
#if !ENGINE_BUILD_SHIPPING
    FCommandDesc ShowCommand("show", "Show Debug Drawing");
    ShowCommand.Category = "Debug";
    ShowCommand.Description = "Switches a type of debug drawing on or off, such as colliders or contacts, or chooses a view mode, such as unlit. Without a name, lists them.";
    ShowCommand.Inputs = {FCommandInput::MakeOptional("name", "text", "The type of debug drawing or the view mode; all or none for every type")};
    ShowCommand.Run = [&Application](const FCommandArguments& Arguments) { return Show(Application, Arguments.GetArgumentOr("name", "")); };
    Commands.Register(MoveTemp(ShowCommand));

    FCommandDesc CameraCommand("camera", "View Through a Camera");
    CameraCommand.Category = "Debug";
    CameraCommand.Description = "Views the world through the camera with a name. Without a name, lists the cameras.";
    CameraCommand.Inputs = {FCommandInput::MakeOptional("name", "text", "The name of the camera's entity")};
    CameraCommand.bCheat = true;
    CameraCommand.Run = [&Application](const FCommandArguments& Arguments) { return Camera(Application, Arguments.GetArgumentOr("name", "")); };
    Commands.Register(MoveTemp(CameraCommand));

    FCommandDesc AwayCommand("away", "Go Away");
    AwayCommand.Category = "Debug";
    AwayCommand.Description = "Lets the program go away for some time and come back, as with a minimized window or on a phone, to try what the game does then.";
    AwayCommand.Inputs = {FCommandInput::MakeOptional("seconds", "number", "How long; left out: 1")};
    AwayCommand.Run = [&Application](const FCommandArguments& Arguments) { return Away(Application, Arguments.GetArgumentOr("seconds", "1")); };
    Commands.Register(MoveTemp(AwayCommand));

    FCommandDesc SurfaceCommand("surface.drop", "Drop the Window's Surface");
    SurfaceCommand.Category = "Debug";
    SurfaceCommand.Description = "Takes the surface that the window shows its picture on, as a phone does. The next frame makes it again.";
    SurfaceCommand.Run = [&Application](const FCommandArguments&) -> TResult<FCommandResult>
    {
        Application.GetSubsystem<MRenderer>().DropSurface();
        return FCommandResult(FString("Dropped the window's surface."));
    };
    Commands.Register(MoveTemp(SurfaceCommand));

    FCommandDesc ExposureCommand("exposure", "Set Exposure");
    ExposureCommand.Category = "Debug";
    ExposureCommand.Description = "Makes the view camera's exposure automatic, or fixes it at an exposure value.";
    ExposureCommand.Inputs = {FCommandInput::MakeRequired("value", "text", "auto, or an exposure value, such as 15 for a sunny day")};
    ExposureCommand.bCheat = true;
    ExposureCommand.Run = [&Application](const FCommandArguments& Arguments) { return Exposure(Application, Arguments.GetArgument("value")); };
    Commands.Register(MoveTemp(ExposureCommand));
#endif
    FCommandDesc SlomoCommand("slomo", "Set Game Speed");
    SlomoCommand.Category = "Debug";
    SlomoCommand.Description = "Sets p.TimeScale: 0.5 is half speed, and 1 is normal.";
    SlomoCommand.Inputs = {FCommandInput::MakeOptional("scale", "number", "The speed; left out: 1")};
    SlomoCommand.bCheat = true;
    SlomoCommand.Run = [&Application](const FCommandArguments& Arguments) { return Slomo(Application, Arguments.GetArgumentOr("scale", "1")); };
    Commands.Register(MoveTemp(SlomoCommand));
}

void LEngineCommandsLibrary::RunStartCommands(MConsole& Console, const FApplicationDesc& Desc)
{
    TArray<FString> Commands;
    if (Desc.Golden.IsSet())
    {
        Commands.Append(Desc.Golden->Exec.Split(";", true));
    }
    if (const TOptional<FString> Exec = Desc.CommandLine.GetValue("Exec"))
    {
        Commands.Append(Exec->Split(";", true));
    }
    for (const FString& Command : Commands)
    {
        Console.Execute(Command);
        // The clear command leaves no answer to log
        if (!Console.GetLines().IsEmpty())
        {
            LLogLibrary::Info(LogApplication, "-Exec: {}", Console.GetLines().Last().Text);
        }
    }
}

#if !ENGINE_BUILD_SHIPPING
TResult<FCommandResult> LEngineCommandsLibrary::Show(MApplication& Application, FStringView Name)
{
    SDebugDrawSubsystem* const Debug = Application.GetSession().FindSubsystem<SDebugDrawSubsystem>();
    if (Debug == nullptr)
    {
        return MakeError("This program has no debug drawing.");
    }
    if (Name.IsEmpty())
    {
        FCommandTable Table;
        Table.Columns = {"Name", "On", "What it shows", "Group"};
        const FName Mode = FName::FromRuntime(Debug->GetMode());
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            const bool bOn = Category.bMode ? Category.Name == Mode : Debug->IsShown(Category.Name.GetText());
            Table.Rows.Add({FString(Category.Name.GetText()), bOn ? "on" : "off", FString(Category.Label), Category.bMode ? FString("View Mode") : FString(Category.Group)});
        }
        Table.Total = Table.Rows.Num();
        FCommandResult Result;
        Result.Table = MoveTemp(Table);
        return Result;
    }

    // A mode is chosen, never switched off; choosing another leaves it
    const FDebugCategory* const Found = Debug->FindCategory(Name);
    if (Name.Equals("all", ECaseSensitivity::Insensitive) || Name.Equals("none", ECaseSensitivity::Insensitive))
    {
        Debug->SetAllShown(Name.Equals("all", ECaseSensitivity::Insensitive));
    }
    else if (Found == nullptr)
    {
        return MakeError("No debug drawing is named '{}'. 'show' lists them.", Name);
    }
    else if (Found->bMode)
    {
        Debug->SetShown(Name, true);
        return FCommandResult(FString::Format("View mode = {}", Debug->GetMode()));
    }
    else
    {
        Debug->SetShown(Name, !Debug->IsShown(Name));
    }
    (void)Application.GetSubsystem<MSettingRegistry>().SetValue(FWorldDebugSettings::ShowName, Debug->GetShownList(), ESettingLayer::Console);
    return FCommandResult(FString::Format("debug.Show = {}", Debug->GetShownList().IsEmpty() ? FString("(none)") : Debug->GetShownList()));
}

TResult<FCommandResult> LEngineCommandsLibrary::Camera(MApplication& Application, FStringView Name)
{
    MWorld& World = Application.GetWorld();
    if (Name.IsEmpty())
    {
        FCommandTable Table;
        Table.Columns = {"Name", "Viewed", "Active", "Priority"};
        const FEntity Viewed = World.FindViewCamera();
        World.Each<CCameraComponent>([&Table, Viewed](FEntity Entity, const CCameraComponent& Camera)
        {
            Table.Rows.Add({FString(Entity.GetName()), Entity == Viewed ? "yes" : "", Camera.bActive ? "yes" : "", FString::Format("{}", Camera.Priority)});
        });
        Table.Total = Table.Rows.Num();
        FCommandResult Result;
        Result.Table = MoveTemp(Table);
        return Result;
    }
    const FEntity Chosen = World.FindEntity(Name);
    if (!Chosen.IsValid() || !Chosen.HasComponent<CCameraComponent>())
    {
        return MakeError("No camera is named '{}'. 'camera' lists them.", Name);
    }
    World.SetViewCamera(Chosen);
    return FCommandResult(FString::Format("Viewing the world through '{}'.", Name));
}

TResult<FCommandResult> LEngineCommandsLibrary::Away(MApplication& Application, FStringView Seconds)
{
    const TOptional<double> Time = Seconds.ToDouble();
    if (!Time.IsSet() || *Time <= 0.0 || *Time > 60.0)
    {
        return MakeError("--seconds takes a number above 0, up to 60, not '{}'.", Seconds);
    }
    Application.GoAway(*Time);
    return FCommandResult(FString::Format("Away for {} s.", *Time));
}

TResult<FCommandResult> LEngineCommandsLibrary::Exposure(MApplication& Application, FStringView Value)
{
    const FEntity Camera = Application.GetWorld().FindViewCamera();
    if (!Camera.IsValid())
    {
        return MakeError("exposure needs a world with a camera.");
    }
    CCameraComponent& Lens = Camera.EditComponent<CCameraComponent>();
    if (Value == "auto")
    {
        Lens.Exposure.bAutomatic = true;
        return FCommandResult(FString::Format("The exposure of '{}' is automatic.", Camera.GetName()));
    }
    // The range also refuses numbers that are not finite
    const FPropertyInfo& Limits = *LReflectionLibrary::GetStruct<FExposureSettings>().Properties.FindByPredicate([](const FPropertyInfo& Property)
    {
        return Property.Name == "ExposureValue";
    });
    const TOptional<double> Number = Value.ToDouble();
    if (!Number.IsSet() || !(*Number >= *Limits.ClampMin && *Number <= *Limits.ClampMax))
    {
        return MakeError("exposure takes auto, or an exposure value from {} to {}, such as 15.", *Limits.ClampMin, *Limits.ClampMax);
    }
    Lens.Exposure.bAutomatic = false;
    Lens.Exposure.ExposureValue = static_cast<float>(*Number);
    return FCommandResult(FString::Format("The exposure of '{}' is fixed at EV {}.", Camera.GetName(), Lens.Exposure.ExposureValue));
}
#endif

TResult<FCommandResult> LEngineCommandsLibrary::Slomo(MApplication& Application, FStringView Scale)
{
    ENGINE_RETURN_IF_ERROR(Application.GetSubsystem<MSettingRegistry>().SetValue(FTimeSettings::TimeScaleName, Scale, ESettingLayer::Console));
    return FCommandResult(FString::Format("p.TimeScale = {}", Application.GetTimeScale()));
}
