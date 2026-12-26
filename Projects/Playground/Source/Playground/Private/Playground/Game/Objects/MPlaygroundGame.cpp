#include "Playground/Game/Objects/MPlaygroundGame.h"

#include "Application/Objects/MApplication.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Playground/Game/Types/FPlaygroundGameSettings.h"
#include "Playground/Round/Subsystems/SRoundSubsystem.h"

/** The log category of the game */
static constexpr FLogCategory LogPlayground("Playground");

/** The input context that is always on */
static constexpr FStringView GameContext = "Game";

/** The actions that the game, the cart and the rocket need */
static constexpr FStringView RequiredActions[] = {"Quit", "Restart", "Move", "Use", "Rise", "Sink", "FlyHome"};

MPlaygroundGame::MPlaygroundGame() = default;

MPlaygroundGame::~MPlaygroundGame() = default;

void MPlaygroundGame::OnStart(MApplication& Application)
{
    App = &Application;
    if (const TResult<void> Ready = SetUp(Application); Ready.IsError())
    {
        LLogLibrary::Error(LogPlayground, "{}", Ready.GetError().Message);
        Application.QuitGame(1);
        return;
    }

    // Play from Here in the editor starts the player at the place that was clicked
    const BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(Application.GetWorld());
    BCharacterBehavior* const Character = Player != nullptr ? Player->GetEntity().FindBehavior<BCharacterBehavior>() : nullptr;
    if (Character != nullptr && Application.GetPlayStart().IsSet())
    {
        Character->Teleport(Application.GetPlayStart().GetValue());
    }
    LLogLibrary::Info(LogPlayground, "Started. Find all coins, then step on the pad. Escape quits.");
}

TResult<void> MPlaygroundGame::SetUp(MApplication& Application)
{
    SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
    ENGINE_RETURN_IF_ERROR(Input.RequireActions(RequiredActions));
    QuitAction = Input.FindAction("Quit");
    RestartAction = Input.FindAction("Restart");
    Input.ActivateContext(GameContext);

    const TResult<FPlaygroundGameSettings> Settings = Application.ReadGameSettings<FPlaygroundGameSettings>();
    ENGINE_RETURN_IF_ERROR(Settings);
    TResult<TUniquePtr<MWidgetScreen>> Loaded =
        MWidgetScreen::Load(Application, Settings.GetValue().Hud);
    ENGINE_RETURN_IF_ERROR(Loaded);
    Hud = Loaded.StealValue();
    return {};
}

void MPlaygroundGame::OnUpdate(MApplication& Application, float /*DeltaTime*/)
{
    const SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
    if (Input.WasActionPressed(QuitAction))
    {
        Application.QuitGame();
    }
    const SRoundSubsystem* const Round = Application.GetWorld().FindSubsystem<SRoundSubsystem>();
    if (Round != nullptr && Round->IsFinished() && Input.WasActionPressed(RestartAction))
    {
        Restart(Application);
    }
}

void MPlaygroundGame::Restart(MApplication& Application)
{
    Application.ResetWorld();
    if (const TResult<int32> Loaded = Application.LoadScene(Application.GetStartupScene()); Loaded.IsError())
    {
        LLogLibrary::Error(LogPlayground, "The valley cannot load again: {}", Loaded.GetError().Message);
    }
}

void MPlaygroundGame::OnDrawUI(const WUICanvasWidget& Canvas, const TOptional<FCameraView>& /*View*/)
{
    const SRoundSubsystem* const Round = App != nullptr ? App->GetWorld().FindSubsystem<SRoundSubsystem>() : nullptr;
    if (Round == nullptr || !Hud.IsValid())
    {
        return;
    }
    const int32 Seconds = static_cast<int32>(Round->GetTime());
    FWidgetBindings Bindings;
    Bindings.Texts.Add("Coins", FString::Format("{} / {}", Round->GetCollectedCount(), Round->GetCoinCount()));
    Bindings.Texts.Add("Time", FString::Format("{}:{:02}", Seconds / 60, Seconds % 60));
    Bindings.Texts.Add("Hint", Round->HasAllCoins() && Round->GetHint().IsEmpty() ? FString("Step on the pad in the middle.") : Round->GetHint());
    Bindings.Texts.Add("Status", Round->GetStatus());
    Bindings.Flags.Add("HasHint", !Round->IsFinished() && (Round->HasAllCoins() || !Round->GetHint().IsEmpty()));
    Bindings.Flags.Add("Finished", Round->IsFinished());
    Hud->Draw(Canvas, Bindings);
}

IMPLEMENT_GAME(MPlaygroundGame)
