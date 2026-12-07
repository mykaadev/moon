#include "Console/Library/FEngineCommands.h"

#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "Debug/MDebugDraw.h"

static constexpr FLogCategory LogApplication{"Application"};

void FEngineCommands::Register(MApplication& Application)
{
    MConsole& Console = Application.GetConsole();
#if !ENGINE_BUILD_SHIPPING
    Console.RegisterCommand({
        .Name = "show",
        .Arguments = "[category | mode | all | none]",
        .Description = "Switch a kind of debug drawing on or off, such as colliders or contacts, or choose a view mode, such as unlit; alone, list them",
        .Run = [&Application](MConsole& Target, TArrayView<const FString> Arguments)
        {
            Show(Application, Target, Arguments);
        },
    });
    Console.RegisterCommand({
        .Name = "camera",
        .Arguments = "[name]",
        .Description = "View the world through the camera with this name; alone, list the cameras",
        .bCheat = true,
        .Run = [&Application](MConsole& Target, TArrayView<const FString> Arguments)
        {
            Camera(Application, Target, Arguments);
        },
    });
    Console.RegisterCommand({
        .Name = "exposure",
        .Arguments = "auto | <exposure value>",
        .Description = "Make the view camera's exposure automatic, or fix it at an exposure value such as 15 for a sunny day",
        .bCheat = true,
        .Run = [&Application](MConsole& Target, TArrayView<const FString> Arguments)
        {
            Exposure(Application, Target, Arguments);
        },
    });
#endif
    Console.RegisterCommand({
        .Name = "slomo",
        .Arguments = "<scale>",
        .Description = "Set p.TimeScale: 0.5 is half speed, 1 is normal",
        .bCheat = true,
        .Run = [&Application](MConsole& Target, TArrayView<const FString> Arguments)
        {
            Slomo(Application, Target, Arguments);
        },
    });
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
        FLog::Info(LogApplication, "-Exec: {}", Console.GetLines().Last().Text);
    }
}

#if !ENGINE_BUILD_SHIPPING
void FEngineCommands::Show(MApplication& Application, MConsole& Console, TArrayView<const FString> Arguments)
{
    MDebugDraw* const Debug = Application.GetSession().GetSubsystem<MDebugDraw>();
    if (Debug == nullptr)
    {
        return;
    }
    if (Arguments.IsEmpty())
    {
        const FStringView Mode = Debug->GetMode();
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            const bool bOn = Category.bMode ? Category.Name.Equals(Mode, ECaseSensitivity::Insensitive) : Debug->IsShown(Category.Name);
            Console.Print(FString::Format("{} {} ({}, {}){}", bOn ? "on " : "off", Category.Name, Category.Label, Category.Group, Category.bMode ? " [mode]" : ""));
        }
        return;
    }

    // A mode is chosen, never switched off: choosing another, or lit, leaves it. All and none leave the mode as it is
    const FString& Name = Arguments[0];
    const FDebugCategory* const Found = Debug->FindCategory(Name);
    if (Name.Equals("all", ECaseSensitivity::Insensitive) || Name.Equals("none", ECaseSensitivity::Insensitive))
    {
        for (const FDebugCategory& Category : Debug->GetCategories())
        {
            if (!Category.bMode)
            {
                Debug->SetShown(Category.Name, Name.Equals("all", ECaseSensitivity::Insensitive));
            }
        }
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
    (void)Application.GetSettings().SetValue("debug.Show", Debug->GetShownList(), ESettingLayer::Console);
    Console.Print(FString::Format("debug.Show = {}", Debug->GetShownList().IsEmpty() ? FString("(none)") : Debug->GetShownList()), EConsoleTone::Success);
}

void FEngineCommands::Camera(MApplication& Application, MConsole& Console, TArrayView<const FString> Arguments)
{
    MWorld& World = Application.GetWorld();
    const MEntity Viewed = World.FindViewCamera();
    int32 Highest = 0;
    const bool bList = Arguments.IsEmpty();
    World.Each<FCameraComponent>([&Console, &Highest, Viewed, bList](MEntity Entity, const FCameraComponent& Camera)
        {
        Highest = FMath::Max(Highest, Camera.Priority);
        if (bList)
        {
            Console.Print(FString::Format("{} {} (priority {}{})", Entity == Viewed ? "view" : "    ", Entity.GetName(), Camera.Priority, Camera.bActive ? "" : ", off"));
        } });
    if (bList)
    {
        return;
    }
    TArray<FString> Words;
    for (const FString& Word : Arguments)
    {
        Words.Add(Word);
    }
    const FString Name = FString::Join(Words, " ");
    const MEntity Chosen = World.Find(Name);
    if (!Chosen.IsValid() || !Chosen.Has<FCameraComponent>())
    {
        Console.Print(FString::Format("No camera is named '{}'. 'camera' lists them.", Name), EConsoleTone::Error);
        return;
    }

    // The active camera with the highest priority is the view, so the chosen one goes above the others
    FCameraComponent& Camera = Chosen.Edit<FCameraComponent>();
    Camera.bActive = true;
    if (Chosen != Viewed)
    {
        Camera.Priority = Highest + 1;
    }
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
    FCameraComponent& Lens = Camera.Edit<FCameraComponent>();
    if (Arguments.Num() == 1 && Arguments[0] == "auto")
    {
        Lens.Exposure.bAutomatic = true;
        Console.Print(FString::Format("The exposure of '{}' is automatic.", Camera.GetName()), EConsoleTone::Success);
        return;
    }
    // Exposure values from a moonless night to well past the brightest sunlit snow; the
    // range also refuses numbers that are not finite
    static constexpr double LowestExposureValue = -10.0;
    static constexpr double HighestExposureValue = 25.0;
    const TOptional<double> Value = Arguments.Num() == 1 ? Arguments[0].View().ToDouble() : TOptional<double>();
    if (!Value.IsSet() || !(Value.GetValue() >= LowestExposureValue && Value.GetValue() <= HighestExposureValue))
    {
        Console.Print("exposure takes auto, or an exposure value from -10 to 25, such as 15.", EConsoleTone::Error);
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
    if (const TResult<void> Set = Application.GetSettings().SetValue("p.TimeScale", Scale, ESettingLayer::Console); Set.IsError())
    {
        Console.Print(Set.GetError().Message, EConsoleTone::Error);
        return;
    }
    Console.Print(FString::Format("p.TimeScale = {}", Application.GetTimeScale()), EConsoleTone::Success);
}
