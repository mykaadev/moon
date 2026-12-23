#include "Console/Library/FEngineCommands.h"

#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"
#include "Reflection/Library/FReflection.h"
#include "Settings/MSettings.h"
#include "World/Data/FWorldDebugSettings.h"

static constexpr FLogCategory LogApplication = FLogCategory("Application");

void FEngineCommands::Register(MApplication& Application)
{
    MConsole& Console = Application.GetConsole();
#if !ENGINE_BUILD_SHIPPING
    FConsoleCommandDesc ShowCommand;
    ShowCommand.Name = "show";
    ShowCommand.Arguments = "[category | mode | all | none]";
    ShowCommand.Description = "Switch a type of debug drawing on or off, such as colliders or contacts, or choose a view mode, such as unlit; alone, list them";
    ShowCommand.Run = Bind(Application, &Show);
    Console.RegisterCommand(MoveTemp(ShowCommand));

    FConsoleCommandDesc CameraCommand;
    CameraCommand.Name = "camera";
    CameraCommand.Arguments = "[name]";
    CameraCommand.Description = "View the world through the camera with this name; alone, list the cameras";
    CameraCommand.bCheat = true;
    CameraCommand.Run = Bind(Application, &Camera);
    Console.RegisterCommand(MoveTemp(CameraCommand));

    FConsoleCommandDesc ExposureCommand;
    ExposureCommand.Name = "exposure";
    ExposureCommand.Arguments = "auto | <exposure value>";
    ExposureCommand.Description = "Make the view camera's exposure automatic, or fix it at an exposure value such as 15 for a sunny day";
    ExposureCommand.bCheat = true;
    ExposureCommand.Run = Bind(Application, &Exposure);
    Console.RegisterCommand(MoveTemp(ExposureCommand));
#endif
    FConsoleCommandDesc SlomoCommand;
    SlomoCommand.Name = "slomo";
    SlomoCommand.Arguments = "<scale>";
    SlomoCommand.Description = "Set p.TimeScale: 0.5 is half speed, 1 is normal";
    SlomoCommand.bCheat = true;
    SlomoCommand.Run = Bind(Application, &Slomo);
    Console.RegisterCommand(MoveTemp(SlomoCommand));
}

TFunction<void(MConsole&, TArrayView<const FString>)> FEngineCommands::Bind(MApplication& Application, void (*Command)(MApplication&, MConsole&, TArrayView<const FString>))
{
    return [&Application, Command](MConsole& Console, TArrayView<const FString> Arguments)
    {
        Command(Application, Console, Arguments);
    };
}

void FEngineCommands::RunStartCommands(MConsole& Console, const FApplicationDesc& Desc)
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
            FLog::Info(LogApplication, "-Exec: {}", Console.GetLines().Last().Text);
        }
    }
}

#if !ENGINE_BUILD_SHIPPING
void FEngineCommands::Show(MApplication& Application, MConsole& Console, TArrayView<const FString> Arguments)
{
    MDebugDraw* const Debug = Application.GetSession().FindSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }
    if (Arguments.IsEmpty())
    {
        const FStringView Mode = Debug->GetMode();
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            const bool bOn = Category.bMode ? Category.Name == FName::FromRuntime(Mode) : Debug->IsShown(Category.Name.GetText());
            Console.Print(FString::Format("{} {} ({}, {}){}", bOn ? "on " : "off", Category.Name.GetText(), Category.Label, Category.Group, Category.bMode ? " [mode]" : ""));
        }
        return;
    }

    // A mode is chosen, never switched off; choosing another leaves it
    const FString& Name = Arguments[0];
    const FDebugCategory* const Found = Debug->FindCategory(Name);
    if (Name.Equals("all", ECaseSensitivity::Insensitive) || Name.Equals("none", ECaseSensitivity::Insensitive))
    {
        Debug->SetAllShown(Name.Equals("all", ECaseSensitivity::Insensitive));
    }
    else if (Found == nullptr)
    {
        Console.Print(FString::Format("No debug drawing is named '{}'. 'show' lists them.", Name), EConsoleTone::Error);
        return;
    }
    else if (Found->bMode)
    {
        Debug->SetShown(Name, true);
        Console.Print(FString::Format("View mode = {}", Debug->GetMode()), EConsoleTone::Success);
        return;
    }
    else
    {
        Debug->SetShown(Name, !Debug->IsShown(Name));
    }
    (void)Application.GetSubsystem<MSettings>().SetValue(FWorldDebugSettings::ShowName, Debug->GetShownList(), ESettingLayer::Console);
    Console.Print(FString::Format("debug.Show = {}", Debug->GetShownList().IsEmpty() ? FString("(none)") : Debug->GetShownList()), EConsoleTone::Success);
}

void FEngineCommands::Camera(MApplication& Application, MConsole& Console, TArrayView<const FString> Arguments)
{
    MWorld& World = Application.GetWorld();
    if (Arguments.IsEmpty())
    {
        const MEntity Viewed = World.FindViewCamera();
        World.Each<FCameraComponent>([&Console, Viewed](MEntity Entity, const FCameraComponent& Camera)
        {
            Console.Print(FString::Format("{} {} (priority {}{})", Entity == Viewed ? "view" : "    ", Entity.GetName(), Camera.Priority, Camera.bActive ? "" : ", off"));
        });
        return;
    }
    const FString Name = FString::Join(Arguments, " ");
    const MEntity Chosen = World.FindEntity(Name);
    if (!Chosen.IsValid() || !Chosen.HasComponent<FCameraComponent>())
    {
        Console.Print(FString::Format("No camera is named '{}'. 'camera' lists them.", Name), EConsoleTone::Error);
        return;
    }
    World.SetViewCamera(Chosen);
    Console.Print(FString::Format("Viewing the world through '{}'.", Name), EConsoleTone::Success);
}

void FEngineCommands::Exposure(MApplication& Application, MConsole& Console, TArrayView<const FString> Arguments)
{
    const MEntity Camera = Application.GetWorld().FindViewCamera();
    if (!Camera.IsValid())
    {
        Console.Print("exposure needs a world with a camera.", EConsoleTone::Error);
        return;
    }
    FCameraComponent& Lens = Camera.EditComponent<FCameraComponent>();
    if (Arguments.Num() == 1 && Arguments[0] == "auto")
    {
        Lens.Exposure.bAutomatic = true;
        Console.Print(FString::Format("The exposure of '{}' is automatic.", Camera.GetName()), EConsoleTone::Success);
        return;
    }
    // The range also refuses numbers that are not finite
    const FPropertyInfo& Limits = *FReflection::GetStruct<FExposureSettings>().Properties.FindByPredicate([](const FPropertyInfo& Property)
    {
        return Property.Name == "ExposureValue";
    });
    const TOptional<double> Value = Arguments.Num() == 1 ? Arguments[0].View().ToDouble() : TOptional<double>();
    if (!Value.IsSet() || !(Value.GetValue() >= Limits.ClampMin.GetValue() && Value.GetValue() <= Limits.ClampMax.GetValue()))
    {
        Console.Print(FString::Format("exposure takes auto, or an exposure value from {} to {}, such as 15.", Limits.ClampMin.GetValue(), Limits.ClampMax.GetValue()), EConsoleTone::Error);
        return;
    }
    Lens.Exposure.bAutomatic = false;
    Lens.Exposure.ExposureValue = static_cast<float>(Value.GetValue());
    Console.Print(FString::Format("The exposure of '{}' is fixed at EV {}.", Camera.GetName(), Lens.Exposure.ExposureValue), EConsoleTone::Success);
}
#endif

void FEngineCommands::Slomo(MApplication& Application, MConsole& Console, TArrayView<const FString> Arguments)
{
    const FString Scale = Arguments.IsEmpty() ? FString("1") : Arguments[0];
    const TResult<void> Set = Application.GetSubsystem<MSettings>().SetValue(FTimeSettings::TimeScaleName, Scale, ESettingLayer::Console);
    Console.PrintResult(Set, FString::Format("p.TimeScale = {}", Application.GetTimeScale()));
}
