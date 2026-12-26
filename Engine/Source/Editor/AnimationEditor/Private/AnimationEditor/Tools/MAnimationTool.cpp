#include "AnimationEditor/Tools/MAnimationTool.h"

#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"
#include "AnimationEditor/Libraries/LAnimatorCommandsLibrary.h"
#include "AnimationEditor/Models/Libraries/LModelSetsLibrary.h"
#include "AnimationEditor/Sheets/Libraries/LSheetAnimationsLibrary.h"
#include "AnimationEditor/Sheets/Libraries/LSheetRowsLibrary.h"
#include "AnimationEditor/Sheets/Widgets/WSheetDialogWidget.h"
#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "World/Components/CSpriteComponent.h"

MAnimationTool::MAnimationTool(IEditorContext& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    RegisterCommands();
}

bool MAnimationTool::ShowSprite(FEntity Entity, float Seconds, CSpriteComponent& Sprite) const
{
    return LAnimatorsLibrary::ShowAt(Entity, Seconds, Editor.GetApplication().GetSession(), Sprite);
}

void MAnimationTool::DrawOverlay()
{
    if (const FAssetId Made = WSheetDialogWidget::Draw(Sheet, Editor); Made.IsValid())
    {
        (void)Editor.RunCommand("asset.open", FCommandArguments().SetArgument("asset", Made.ToString()));
    }
}

void MAnimationTool::RegisterCommands()
{
    const auto IsEditing = [this]() { return !Editor.IsPlaying(); };
    const FCommandInput Texture = FCommandInput::MakeRequired("asset", "asset", "A texture that is cut into pieces that lie in rows, each row an animation");

    FCommandDesc Open("animation.sheet", "Make Animations\xE2\x80\xA6");
    Open.Category = "Animation";
    Open.Description = "Makes flipbooks of the rows of a sheet, and puts them into an animation set. Asks for the names first.";
    Open.Inputs = {Texture};
    Open.CanRun = IsEditing;
    Open.RunsWhen = "while the game is stopped";
    Open.bBuiltIn = true;
    Open.Menus = {FString::Format("{}.{}", FEditorMenus::ContentBrowserContext.GetText(), FAssetsAssetTypes::Texture.GetText()), FString(FEditorMenus::SpriteSheet.GetText())};
    Open.Run = [this](const FCommandArguments& Arguments) { return OpenSheet(Arguments); };
    RegisterCommand(MoveTemp(Open));

    FCommandDesc Make("animation.make", "Make Animations of a Sheet");
    Make.Category = "Animation";
    Make.Description = "Makes a flipbook of each row of a sheet, and puts them into an animation set as one undo step.";
    Make.Inputs = {Texture,
        FCommandInput::MakeRequired("rows", "text", "A name for each row from the top, with where the character looks: \"Walk Right, Walk Up, Walk Down, Hit\". - leaves a row out"),
        FCommandInput::MakeOptional("set", "asset", "The animation set that gets them; left out, a new one beside the texture"),
        FCommandInput::MakeOptional("layer", "text", "What the sheet draws, such as Weapon; left out, the whole character"),
        FCommandInput::MakeOptional("speed", "number", "The frames per second; left out, 12"),
        FCommandInput::MakeOptional("once", "text", "The names of the animations that do not start again, such as \"Hit, Die\""),
        FCommandInput::MakeOptional("mirror", "bool", "Whether a side without a row shows the other one mirrored; left out, true"),
    };
    Make.CanRun = IsEditing;
    Make.RunsWhen = "while the game is stopped";
    Make.bUndoable = true;
    Make.bBuiltIn = true;
    Make.Run = [this](const FCommandArguments& Arguments) { return MakeAnimations(Arguments); };
    RegisterCommand(MoveTemp(Make));

    RegisterCommand(LModelSetsLibrary::MakeCommand(Editor));
    for (FCommandDesc& Command : LAnimatorCommandsLibrary::Make(Editor))
    {
        RegisterCommand(MoveTemp(Command));
    }
}

TResult<FCommandResult> MAnimationTool::OpenSheet(const FCommandArguments& Arguments)
{
    const TResult<FAssetEntry> Texture = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::Texture);
    ENGINE_RETURN_IF_ERROR(Texture);
    ENGINE_RETURN_IF_ERROR(LSheetAnimationsLibrary::Read(Sheet, Editor, Texture->Id));
    Sheet.bOpen = true;
    return FCommandResult();
}

TResult<FCommandResult> MAnimationTool::MakeAnimations(const FCommandArguments& Arguments)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FAssetEntry> Texture = Registry.Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::Texture);
    ENGINE_RETURN_IF_ERROR(Texture);
    FSheetDialogData Data;
    ENGINE_RETURN_IF_ERROR(LSheetAnimationsLibrary::Read(Data, Editor, Texture->Id));
    ENGINE_RETURN_IF_ERROR(LSheetRowsLibrary::Read(Data.Rows, Arguments.GetArgument("rows")));
    if (Arguments.FindArgument("set") != nullptr)
    {
        const TResult<FAssetEntry> Set = Registry.Resolve(Arguments.GetArgument("set"), "AnimationSet");
        ENGINE_RETURN_IF_ERROR(Set);
        Data.Options.Set = Set->Id;
    }
    const TOptional<float> Speed = FStringView(Arguments.GetArgumentOr("speed", "12")).ToFloat();
    if (!Speed.IsSet() || *Speed <= 0.0f)
    {
        return MakeError("The speed must be a number of frames per second, such as 12.");
    }
    Data.Options.FramesPerSecond = *Speed;
    Data.Options.bMirror = Arguments.FindArgument("mirror") == nullptr || Arguments.IsOn("mirror");
    Data.Options.Layer = Arguments.GetArgumentOr("layer", "");
    for (const FString& Name : Arguments.GetArgumentOr("once", "").Split(","))
    {
        for (FSheetRow& Row : Data.Rows)
        {
            Row.bLoop &= Row.Sequence != Name.TrimStartAndEnd();
        }
    }
    return LSheetAnimationsLibrary::Make(Data, Editor);
}
