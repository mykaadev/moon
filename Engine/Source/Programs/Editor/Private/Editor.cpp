#include "Editor.h"

#include "Application/Application.h"
#include "Application/Game.h"
#include "Console/Console.h"
#include "ContentBrowserPanel.h"
#include "DetailsPanel.h"
#include "EditorToolbar.h"
#include "OutlinerPanel.h"
#include "ViewportPanel.h"
#include "World/Components.h"

static constexpr FLogCategory LogEditor{"Editor"};

MEditor::MEditor(FStringView InProjectName, FCreateGameFunction InCreateGame)
    : ProjectName(InProjectName), CreateGame(InCreateGame)
{
}

MEditor::~MEditor()
{
    ENGINE_CHECKF(Application == nullptr, "MEditor::OnShutdown did not run before the editor was destroyed.");
}

void MEditor::OnStart(MApplication& InApplication)
{
    Application = &InApplication;
    EditWorld = MWorld::Create();
    Toolbar = MakeUnique<SEditorToolbar>(*this);
    Viewport = MakeUnique<SViewportPanel>(*this);
    Outliner = MakeUnique<SOutlinerPanel>(*this);
    Details = MakeUnique<SDetailsPanel>(*this);
    ContentBrowser = MakeUnique<SContentBrowserPanel>(*this);
    Viewport->Start();
    Outliner->Start();
    Details->Start();
    ContentBrowser->Start();
    FLog::Info(LogEditor, "Editing {}. Play runs the game in the viewport.", ProjectName);

    // Each play control has a command, for the console, scripts and agents
    MConsole& Console = InApplication.GetConsole();
    Console.RegisterCommand({
        .Name = "play",
        .Description = "Play the game in the viewport, in a world of its own",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            Play();
        },
    });
    Console.RegisterCommand({
        .Name = "pause",
        .Description = "Pause the game, or let it run again",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            TogglePause();
        },
    });
    Console.RegisterCommand({
        .Name = "step",
        .Description = "While paused, run the game for one fixed step",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            Step();
        },
    });
    Console.RegisterCommand({
        .Name = "stop",
        .Description = "Stop the game and discard its world",
        .Run = [this](MConsole&, TArrayView<const FString>)
        {
            Stop();
        },
    });
    Console.RegisterCommand({
        .Name = "select",
        .Arguments = "<name>",
        .Description = "Select the first entity of the shown world with that name",
        .Run = [this](MConsole& InConsole, TArrayView<const FString> Arguments)
        {
            const FEntity Found = Arguments.IsEmpty() ? FEntity() : GetShownWorld().Find(Arguments[0]);
            Select(Found);
            if (!Found.IsValid())
            {
                InConsole.Print(Arguments.IsEmpty() ? FStringView("select needs a name, such as select Ship.") : FStringView("No entity has that name."), EConsoleTone::Warning);
            }
        },
    });

    // -Play starts the game at once, for scripts and screenshots
    if (InApplication.GetCommandLine().HasFlag("Play"))
    {
        Play();
    }
}

void MEditor::OnFixedUpdate(MApplication& InApplication, float FixedDeltaTime)
{
    // The game takes a fixed step exactly when its world does: always while running, once for Step
    if (Game.IsValid() && InApplication.IsWorldSteppingNow())
    {
        Game->OnFixedUpdate(InApplication, FixedDeltaTime);
    }
}

void MEditor::OnUpdate(MApplication& InApplication, float DeltaTime)
{
    Toolbar->Draw();
    if (Game.IsValid() && !bPaused)
    {
        Game->OnUpdate(InApplication, DeltaTime);
    }
}

void MEditor::OnRender(MRenderer& Renderer)
{
    Viewport->Render(Renderer);
}

void MEditor::OnShutdown(MApplication& InApplication)
{
    Stop();
    for (const FStringView Command : {"play", "pause", "step", "stop", "select"})
    {
        InApplication.GetConsole().UnregisterCommand(Command);
    }
    ContentBrowser->Stop();
    Details->Stop();
    Outliner->Stop();
    Viewport->Stop();
    ContentBrowser.Reset();
    Details.Reset();
    Outliner.Reset();
    Viewport.Reset();
    Toolbar.Reset();
    EditWorld.Reset();
    Application = nullptr;
}

void MEditor::Play()
{
    if (Game.IsValid())
    {
        return;
    }

    // A fresh world for the game, which fills it in its OnStart as it does when it runs alone
    Application->ResetWorld();
    Application->SetWorldRunning(true);
    bPaused = false;
    Selection = FEntity();
    Game = CreateGame();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);
    FLog::Info(LogEditor, "Playing {}.", ProjectName);
    Game->OnStart(*Application);
}

void MEditor::TogglePause()
{
    if (!Game.IsValid())
    {
        return;
    }
    bPaused = !bPaused;
    Application->SetWorldRunning(!bPaused);
}

void MEditor::Step()
{
    if (Game.IsValid() && bPaused)
    {
        Application->StepWorld();
    }
}

void MEditor::Stop()
{
    if (!Game.IsValid())
    {
        return;
    }

    // The game ends first, then its world, while the game still exists for its behaviors; its
    // input actions go too, so the next Play adds them again
    Game->OnShutdown(*Application);
    Application->ResetWorld();
    Application->GetInput().ClearActions();
    Application->SetWorldRunning(true);
    Game.Reset();
    bPaused = false;
    Selection = FEntity();
    FLog::Info(LogEditor, "Stopped {}; the play world is gone.", ProjectName);
}

MWorld& MEditor::GetShownWorld()
{
    return Game.IsValid() ? Application->GetWorld() : *EditWorld;
}

FEntity MEditor::AddEntity(const FVector& Location)
{
    const FEntity Entity = GetShownWorld().CreateEntity(FString::Format("Entity {}", NextEntityNumber));
    ++NextEntityNumber;
    Entity.Add<FTransformComponent>({.Local = {Location, FQuat::Identity(), FVector::One()}});
    Selection = Entity;
    return Entity;
}

FVector MEditor::GetViewCenter() const
{
    return Viewport->GetViewCenter();
}

void MEditor::DestroySelection()
{
    if (const FEntity Entity = GetSelection(); Entity.IsValid())
    {
        Entity.Destroy();
    }
    Selection = FEntity();
}

MApplication& MEditor::GetApplication() const
{
    ENGINE_CHECKF(Application != nullptr, "The editor's application is used before OnStart or after OnShutdown.");
    return *Application;
}
