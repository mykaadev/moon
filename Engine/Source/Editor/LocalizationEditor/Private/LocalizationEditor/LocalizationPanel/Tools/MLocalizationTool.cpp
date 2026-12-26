#include "LocalizationEditor/LocalizationPanel/Tools/MLocalizationTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/FileSystem/Objects/MFileWatcher.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "Localization/Types/FTextSettings.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationCommandsLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationPanelLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LTextPlacesLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WAddLanguageDialogWidget.h"
#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Types/FUIPanelDesc.h"

MLocalizationTool::MLocalizationTool(IEditorContext& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
    , Translations(InEditor.GetApplication().GetSubsystem<MAssetRegistry>(), InEditor.GetApplication().GetComponentTypes(), InEditor.GetApplication().GetSubsystem<MJobSystem>())
    , Fits(InEditor.GetApplication().GetSubsystem<MAssetRegistry>(), InEditor.GetApplication().GetRegistries().GetRegistry<MWidgetTypeRegistry>(), InEditor.GetApplication().GetUI()), Widget(InEditor, Translations, Fits, Data)
{
    FUIPanelDesc Panel(ToolId, "Localization");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Type;
    Panel.bMainSection = true;
    Panel.DefaultDock = EUIDock::Center;
    Panel.bDocksWhenOpened = true;
    Panel.DefaultSize = FVector2(1100.0f, 640.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    Panel.GetCount = [this]()
    {
        const FTranslationFile* const Shown = LLocalizationPanelLibrary::FindShown(Data, Translations);
        return Shown != nullptr ? LTextListsLibrary::CountLeft(Shown->Status.Coverage[0]) : 0;
    };
    Panel.GetTooltip = [this]()
    {
        return GetTooltip();
    };
    RegisterPanel(MoveTemp(Panel));
    LLocalizationCommandsLibrary::Register(*this, Data, Translations, Editor);
    const FString Content = LPathLibrary::Normalize(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory());
    const FString Source = LPathLibrary::Combine(LPathLibrary::GetDirectory(Content), "Source");
    if (LFileSystemLibrary::IsDirectory(Source))
    {
        TResult<TUniquePtr<MFileWatcher>> Watcher = MFileWatcher::Create(Source);
        LLocalizationPanelLibrary::Tell(Watcher.IsError() ? TResult<void>(Watcher.GetError()) : TResult<void>());
        Code = Watcher.IsOk() ? Watcher.StealValue() : TUniquePtr<MFileWatcher>();
    }
}

MLocalizationTool::~MLocalizationTool() = default;

void MLocalizationTool::Update()
{
    MApplication& Application = Editor.GetApplication();
    Translations.SetSourceLanguage(Application.GetSubsystem<MSettingRegistry>().GetSettings<FTextSettings>().SourceLanguage);
    if (Code.IsValid() && !Code->Poll().IsEmpty())
    {
        Translations.Refresh();
    }
    Translations.Update(static_cast<float>(LSystemLibrary::GetSecondsSince(UpdatedAt)));
    UpdatedAt = LSystemLibrary::GetMonotonicNanoseconds();
    for (const FString& Message : Translations.TakeMessages())
    {
        LUILibrary::Notify(EUINotify::Warning, Message);
    }
    LTextPlacesLibrary::Update(Data, Editor);
}

FString MLocalizationTool::GetTooltip() const
{
    const FTranslationFile* const Shown = LLocalizationPanelLibrary::FindShown(Data, Translations);
    if (Shown == nullptr)
    {
        return FString("Localization");
    }
    const int32 Left = LTextListsLibrary::CountLeft(Shown->Status.Coverage[0]);
    return Left == 0 ? FString::Format("Localization\nEverything is translated into {}.", Shown->GetName())
                     : FString::Format("Localization\n{} left to do in {}.", FString::FormatCount(Left, "text is", "texts are"), Shown->GetName());
}

void MLocalizationTool::DrawOverlay()
{
    WAddLanguageDialogWidget::Draw(Data, Translations);
}
