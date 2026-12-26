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
#include "Localization/Libraries/LTestLanguageLibrary.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"
#include "Localization/Types/FTextSettings.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationCommandsLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationPanelLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LTextPlacesLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WAddLanguageDialogWidget.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WTextBrowserWidget.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WTextOverviewWidget.h"
#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Types/FUIPanelDesc.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The sizes of a card, in UI pixels
static constexpr float CardWidth = 206.0f;
static constexpr float CardHeight = 58.0f;
static constexpr float CardPadding = 9.0f;
static constexpr float CardTop = 7.0f;
static constexpr float BarTop = 27.0f;
static constexpr float BarHeight = 4.0f;

// The width of the search field, and the least one, in UI pixels
static constexpr float SearchWidth = 240.0f;
static constexpr float LeastSearchWidth = 100.0f;

// The filters that the row at the top has, in the order of ETextFilter
static constexpr FStringView Filters[] = {"All", "Missing", "Changed", "Wrong"};

MLocalizationTool::MLocalizationTool(IEditorContext& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
    , Translations(InEditor.GetApplication().GetSubsystem<MAssetRegistry>(), InEditor.GetApplication().GetComponentTypes(), InEditor.GetApplication().GetSubsystem<MJobSystem>())
    , Fits(InEditor.GetApplication().GetSubsystem<MAssetRegistry>(), InEditor.GetApplication().GetRegistries().GetRegistry<MWidgetTypeRegistry>(), InEditor.GetApplication().GetUI())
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
        Draw();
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

void MLocalizationTool::Draw()
{
    LLocalizationPanelLibrary::Update(Data, Translations);
    RunKeys();
    const bool bCards = !ShowsTexts() || DoCardsFit(LUILibrary::GetAvailableSize().X);
    DrawBar(bCards);
    if (Translations.IsReady() && bCards)
    {
        DrawCards();
    }
    LUILibrary::Separator();
    const float Status = LUILibrary::GetFieldHeight() + LUILibrary::GetItemSpacing().Y * 2.0f + 1.0f;
    const float Height = LMathLibrary::Max(LUILibrary::GetAvailableSize().Y - Status, LUILibrary::Scaled(80.0f));
    if (!Translations.IsReady())
    {
        LUILibrary::BeginRegion("Localization.Reading", FVector2(LUILibrary::GetAvailableSize().X, Height));
        LUILibrary::Text("Reading the texts of the project\xE2\x80\xA6", EUITone::Faint);
        LUILibrary::EndRegion();
    }
    else if (ShowsTexts())
    {
        WTextBrowserWidget::Draw(Data, Translations, Fits, Editor, Height);
    }
    else
    {
        WTextOverviewWidget::Draw(Data, Translations, Editor, Height);
    }
    DrawStatus();
}

void MLocalizationTool::RunKeys()
{
    if (!LUILibrary::IsPanelFocused())
    {
        // A question about unsaved changes, or the scene that opened
        Data.bWantedAsked = true;
        return;
    }
    if (Data.bWantedAsked)
    {
        Data.WantedScene = FAssetId();
    }

    // Held, so that Ctrl Z here never changes the scene. In a field, only the ones of a text have these steps
    for (const FStringView Keys : {"Ctrl Z", "Ctrl Y", "Ctrl Shift Z"})
    {
        LUILibrary::HoldShortcut(Keys);
        if (LUILibrary::IsShortcutPressed(Keys, Data.bTyping))
        {
            LLocalizationPanelLibrary::MoveStep(Data, Translations, Keys == "Ctrl Z");
        }
    }
    if (!Data.bTexts)
    {
        return;
    }
    if (LUILibrary::IsShortcutPressed("Ctrl Enter", true))
    {
        LLocalizationPanelLibrary::PickNextLeft(Data, Translations);
    }
    if (LUILibrary::IsShortcutPressed("Alt Down", true))
    {
        LLocalizationPanelLibrary::Pick(Data, LTextListsLibrary::FindBeside(Data.List, Data.Picked, 1), true);
    }
    if (LUILibrary::IsShortcutPressed("Alt Up", true))
    {
        LLocalizationPanelLibrary::Pick(Data, LTextListsLibrary::FindBeside(Data.List, Data.Picked, -1), true);
    }
}

void MLocalizationTool::DrawBar(bool bCards)
{
    static constexpr FStringView Views[] = {"Overview", "Texts"};
    static constexpr FStringView Tooltips[] = {"Overview\nHow much is translated in each language.", "Texts\nEvery text with its translation in one language."};
    int32 View = Data.bTexts ? 1 : 0;
    if (LUILibrary::Segmented("Localization.View", Views, View, Tooltips))
    {
        Data.bTexts = View == 1;
        Data.bReveal = true;
    }
    const FString Preview = FString::Format("Preview: {} {}", LLocalizationPanelLibrary::GetShownLanguage(Editor), LUILibrary::IconText(EUIIcon::ChevronDown));
    const float Gap = LUILibrary::GetItemSpacing().X;
    const float Buttons = LUILibrary::GetButtonWidth(Preview) + LUILibrary::GetButtonWidth("Add Language", EUIIcon::Plus) + Gap;
    const float Search = LUILibrary::Scaled(SearchWidth) + LUILibrary::GetSegmentedWidth(Filters) + LUILibrary::MeasureText("20,000 texts") + Gap * 4.0f;
    LUILibrary::SameLine();
    const bool bButtonsFit = LUILibrary::GetAvailableSize().X >= Buttons;
    const bool bOneRow = LUILibrary::GetAvailableSize().X >= Buttons + Search;
    if (ShowsTexts() && bOneRow)
    {
        DrawSearch();
        LUILibrary::SameLine();
    }
    if (!bButtonsFit)
    {
        LUILibrary::Space(0.0f);
    }
    LUILibrary::AlignRight(LMathLibrary::Min(Buttons, LUILibrary::GetAvailableSize().X));
    DrawPreview(Preview);
    LUILibrary::SameLine();
    if (LUILibrary::Button("Add Language", EUIButton::Outline, EUIIcon::Plus))
    {
        WAddLanguageDialogWidget::Open(Data);
    }
    LUILibrary::Tooltip("Add Language\nMakes the file that holds the translations of one language.");
    if (!bCards)
    {
        DrawLanguageMenu();
        LUILibrary::SameLine();
        if (bOneRow || LUILibrary::GetAvailableSize().X < LUILibrary::Scaled(LeastSearchWidth) + LUILibrary::GetSegmentedWidth(Filters) + Gap)
        {
            LUILibrary::Space(0.0f);
        }
    }
    if (ShowsTexts() && !bOneRow)
    {
        DrawSearch();
    }
}

void MLocalizationTool::DrawSearch()
{
    const float Room = LUILibrary::GetAvailableSize().X - LUILibrary::GetSegmentedWidth(Filters) - LUILibrary::GetItemSpacing().X;
    LUILibrary::SetNextWidth(LMathLibrary::Clamp(Room, LUILibrary::Scaled(LeastSearchWidth), LUILibrary::Scaled(SearchWidth)));
    (void)LUILibrary::SearchBox("Localization.Search", Data.Query.Search, "Search texts, translations and keys");
    LUILibrary::SameLine();
    int32 Filter = static_cast<int32>(Data.Query.Filter);
    if (LUILibrary::Segmented("Localization.Filter", Filters, Filter))
    {
        Data.Query.Filter = static_cast<ETextFilter>(Filter);
    }
    const FString Count = FString::FormatCount(Data.List.Ids.Num(), "text", "texts");
    LUILibrary::SameLine();
    if (LUILibrary::GetAvailableSize().X < LUILibrary::MeasureText(Count))
    {
        LUILibrary::Space(0.0f);
        return;
    }
    LUILibrary::AlignToFields();
    LUILibrary::Text(Count, EUITone::Faint);
}

void MLocalizationTool::DrawPreview(const FString& Label)
{
    const bool bPreviewing = LLocalizationPanelLibrary::IsPreviewing(Editor);
    if (LUILibrary::Button(FString::Format("{}###Preview", Label), bPreviewing ? EUIButton::Secondary : EUIButton::Outline))
    {
        LUILibrary::OpenPopupMenu("Localization.Preview");
    }
    LUILibrary::Tooltip("Preview\nThe language in which the scene and the game show here. It changes no setting and ends with the editor.");
    if (!LUILibrary::BeginPopupMenu("Localization.Preview"))
    {
        return;
    }
    const SLocalizationSubsystem& Localization = Editor.GetApplication().GetSubsystem<SLocalizationSubsystem>();
    TOptional<FString> Wanted;
    for (const FLanguageInfo& Info : Localization.GetLanguages())
    {
        const MUIIdScope Scope(Info.Code);
        if (LUILibrary::MenuItem(LLocalizationPanelLibrary::GetName(Info), "", Info.Code == Localization.GetLanguage()))
        {
            Wanted = Info.Code;
        }
    }
    if (LUILibrary::MenuItem("Test language", "", Localization.GetLanguage() == LTestLanguageLibrary::Code))
    {
        Wanted = FString(LTestLanguageLibrary::Code);
    }
    LUILibrary::Separator();
    if (LUILibrary::MenuItem("Stop Preview", "", false, bPreviewing))
    {
        Wanted = FString();
    }
    LUILibrary::EndPopupMenu();
    if (Wanted.IsSet())
    {
        LLocalizationPanelLibrary::Tell(LLocalizationPanelLibrary::Preview(Editor, *Wanted));
    }
}

bool MLocalizationTool::DoCardsFit(float Room) const
{
    // One for each language, the source language and the test language
    const float Cards = static_cast<float>(Translations.GetLanguages().Num() + 2);
    return Room >= Cards * LUILibrary::Scaled(CardWidth) + (Cards - 1.0f) * LUILibrary::GetItemSpacing().X;
}

void MLocalizationTool::DrawCards()
{
    const int32 PerRow = LMathLibrary::Max(1, static_cast<int32>((LUILibrary::GetAvailableSize().X + LUILibrary::GetItemSpacing().X) / (LUILibrary::Scaled(CardWidth) + LUILibrary::GetItemSpacing().X)));
    FLanguageCard Source;
    Source.Id = "Source";
    Source.Name = Translations.GetSourceName();
    Source.Detail = "source";
    (void)DrawCard(Source,
        FString::Format("{} in {}", FString::FormatCount(Translations.GetTexts().Texts.Num(), "text", "texts"),
            FString::FormatCount(Translations.GetCategoryCount(), "category", "categories")));
    LUILibrary::Tooltip("The language in which the texts of the project are written. Its file holds the notes for translators.");
    int32 Count = 1;
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        if (Count % PerRow != 0)
        {
            LUILibrary::SameLine();
        }
        DrawLanguageCard(File);
        ++Count;
    }
    if (Count % PerRow != 0)
    {
        LUILibrary::SameLine();
    }
    FLanguageCard Test;
    Test.Id = "Test";
    Test.Name = "Test language";
    Test.bPicked = Editor.GetApplication().GetSubsystem<SLocalizationSubsystem>().GetLanguage() == LTestLanguageLibrary::Code;
    Test.Detail = Test.bPicked ? "showing now" : "made by itself";
    Test.bClickable = true;
    if (DrawCard(Test, LTestLanguageLibrary::Translate("Longer text, to find gaps")))
    {
        LLocalizationPanelLibrary::Tell(LLocalizationPanelLibrary::Preview(Editor, Test.bPicked ? FStringView() : LTestLanguageLibrary::Code));
    }
    LUILibrary::Tooltip("Test language\nClick to show the game in it, or to end that. Words without accents cannot be translated yet, and ones that are cut need more room.");
}

bool MLocalizationTool::DrawCard(const FLanguageCard& Card, const TFunction<void(const WUICanvasWidget&)>& DrawRest)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const WUICanvasWidget Canvas(FString::Format("Localization.Card.{}", Card.Id), FVector2(LUILibrary::Scaled(CardWidth), LUILibrary::Scaled(CardHeight)));
    const FVector2 Size = Canvas.GetSize();
    const float Padding = LUILibrary::Scaled(CardPadding);
    const float Rounding = LUILibrary::Scaled(4.0f);
    const float Top = LUILibrary::Scaled(CardTop);
    const float DetailWidth = LUILibrary::MeasureText(Card.Detail);
    Canvas.FillRect(FVector2(), Size, Card.bClickable && Canvas.IsHovered() ? Colors.Hover : Colors.Raised, Rounding);
    Canvas.StrokeRect(FVector2(), Size, Card.bPicked ? Colors.Accent : Colors.Line, LUILibrary::Scaled(1.0f), Rounding);
    Canvas.Text(FVector2(Size.X - Padding - DetailWidth, Top), Card.Detail, Card.bStrongDetail ? Colors.Text : Colors.TextFaint);
    {
        const MUIFontScope Font(EUIFont::Strong);
        Canvas.TextInBox(FVector2(Padding, Top), FVector2(Size.X - Padding * 1.5f - DetailWidth, Top + LUILibrary::GetLineHeight(EUIFont::Strong)), Card.Name, Colors.Text);
    }
    DrawRest(Canvas);
    return Canvas.WasClicked();
}

bool MLocalizationTool::DrawCard(const FLanguageCard& Card, FStringView Line)
{
    return DrawCard(Card, [Line](const WUICanvasWidget& Canvas)
    {
        const MUIFontScope Font(EUIFont::Small);
        const float Padding = LUILibrary::Scaled(CardPadding);
        const float Bottom = Canvas.GetSize().Y - LUILibrary::Scaled(CardTop);
        Canvas.TextInBox(FVector2(Padding, Bottom - LUILibrary::GetLineHeight(EUIFont::Small)), FVector2(Canvas.GetSize().X - Padding, Bottom), Line, LUILibrary::GetStyle().Colors.TextFaint);
    });
}

void MLocalizationTool::DrawLanguageCard(const FTranslationFile& File)
{
    FLanguageCard Card;
    Card.Id = File.Asset.ToString();
    Card.Name = File.GetName();
    if (!File.IsLanguage())
    {
        const FString Why = File.Twin.IsEmpty() ? File.Problem
                                                : FString::Format("{} is the same language, and the game uses that file. Move the translations there, and delete this one.", File.Twin);
        (void)DrawCard(Card, File.Twin.IsEmpty() ? "cannot be read" : "is there twice");
        LUILibrary::Tooltip(FString::Format("{}\n{}", File.Title, Why));
        return;
    }
    const FTextCoverage& Coverage = File.Status.Coverage[0];
    Card.Detail = FString::Format("{} %", Coverage.GetPercent());
    Card.bStrongDetail = true;
    Card.bPicked = Data.bTexts && File.Language.Code == Data.Query.Language;
    Card.bClickable = true;
    TOptional<ETextFilter> Filter;
    const bool bClicked = DrawCard(Card, [&File, &Coverage, &Filter](const WUICanvasWidget& Canvas)
    {
        const float Padding = LUILibrary::Scaled(CardPadding);
        Filter = WTextOverviewWidget::DrawBar(Canvas, FVector2(Padding, LUILibrary::Scaled(BarTop)), FVector2(Canvas.GetSize().X - Padding, LUILibrary::Scaled(BarTop + BarHeight)), Coverage, File.GetName());
        DrawCounts(Canvas, File);
    });
    if (!Filter.IsSet())
    {
        // The bar has its own
        LUILibrary::Tooltip(File.Problem.IsEmpty() ? FString::Format("{}\n{}. Click to see its texts.", File.GetName(), WTextOverviewWidget::GetCounts(Coverage))
                                            : FString::Format("{}\n{}", File.Title, File.Problem));
    }
    if (!bClicked)
    {
        return;
    }
    FTextQuery Query;
    if (Data.bTexts && !Filter.IsSet())
    {
        // The same texts in another language
        Query = Data.Query;
    }
    Query.Language = File.Language.Code;
    Query.Filter = Filter.IsSet() ? *Filter : Query.Filter;
    LLocalizationPanelLibrary::ShowTexts(Data, MoveTemp(Query));
}

void MLocalizationTool::DrawCounts(const WUICanvasWidget& Canvas, const FTranslationFile& File)
{
    const FTextCoverage& Coverage = File.Status.Coverage[0];
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const MUIFontScope Font(EUIFont::Small);
    const float Line = Canvas.GetSize().Y - LUILibrary::Scaled(CardTop) - LUILibrary::GetLineHeight(EUIFont::Small);
    const float Padding = LUILibrary::Scaled(CardPadding);
    if (!File.bRead || LTextListsLibrary::CountLeft(Coverage) == 0)
    {
        Canvas.Text(FVector2(Padding, Line), File.bRead ? "everything is translated" : "cannot be read now", File.bRead ? Colors.TextFaint : Colors.Error);
        return;
    }
    TArray<FString> Others;
    if (Coverage.Missing > 0)
    {
        Others.Add(FString::Format("{} missing", FString::GroupDigits(Coverage.Missing)));
    }
    if (Coverage.Changed > 0)
    {
        Others.Add(FString::Format("{} changed", FString::GroupDigits(Coverage.Changed)));
    }
    static constexpr FStringView Dot = " \xC2\xB7 ";
    const FString Wrong = Coverage.Wrong > 0 ? FString::Format("{} wrong", FString::GroupDigits(Coverage.Wrong)) : FString();
    const auto Join = [&Others, &Wrong]()
    {
        return FString::Join(Others, Dot) + (Others.IsEmpty() || Wrong.IsEmpty() ? FStringView() : Dot);
    };
    while (Others.Num() + (Wrong.IsEmpty() ? 0 : 1) > 1 && Padding * 2.0f + LUILibrary::MeasureText(Join() + Wrong) > Canvas.GetSize().X)
    {
        Others.RemoveAt(0);
    }
    Canvas.Text(FVector2(Padding, Line), Join(), Colors.TextFaint);
    Canvas.Text(FVector2(Padding + LUILibrary::MeasureText(Join()), Line), Wrong, Colors.Error);
}

void MLocalizationTool::DrawLanguageMenu()
{
    const FTranslationFile* const Shown = Translations.Find(Data.Query.Language);
    if (Shown == nullptr)
    {
        return;
    }
    if (LUILibrary::Button(FString::Format("{} {} % {}###Language", Shown->GetName(), Shown->Status.Coverage[0].GetPercent(), LUILibrary::IconText(EUIIcon::ChevronDown)), EUIButton::Outline))
    {
        LUILibrary::OpenPopupMenu("Localization.Language");
    }
    LUILibrary::Tooltip("Language\nThe language to translate into.");
    if (!LUILibrary::BeginPopupMenu("Localization.Language"))
    {
        return;
    }
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        const MUIIdScope Scope(File.Language.Code);
        if (File.IsLanguage()
            && LUILibrary::MenuItem(File.GetName(), FString::Format("{} %", File.Status.Coverage[0].GetPercent()), File.Language.Code == Data.Query.Language))
        {
            Data.Query.Language = File.Language.Code;
        }
    }
    LUILibrary::EndPopupMenu();
}

void MLocalizationTool::DrawStatus()
{
    LUILibrary::Separator();
    int32 Moved = 0;
    const FTranslationFile* Bad = nullptr;
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        Moved += File.HasEdits() || !File.IsLanguage() ? 0 : File.MovedCount;
        Bad = Bad == nullptr && (!File.Problem.IsEmpty() || !File.Twin.IsEmpty()) ? &File : Bad;
    }
    Bad = Bad == nullptr && !Translations.GetSource().Problem.IsEmpty() ? &Translations.GetSource() : Bad;
    LUILibrary::AlignToFields();
    if (Bad != nullptr)
    {
        // A mistake in a line starts with the file and the line
        FString Words = Bad->Problem.StartsWith(Bad->Title) ? Bad->Problem : FString::Format("{}: {}", Bad->Title, Bad->Problem);
        if (Bad->Problem.IsEmpty())
        {
            Words = FString::Format("{} and {} are the same language. The game uses the first one.", Bad->Twin, Bad->Title);
        }
        LUILibrary::TextClipped(Words.Replace("\n", " "), LUILibrary::GetAvailableSize().X, EUITone::Error);
        LUILibrary::Tooltip(Words);
        return;
    }
    if (Moved > 0)
    {
        LUILibrary::Text(FString::Format("{} went along with the texts. Players see them once the file is saved.", FString::FormatCount(Moved, "translation", "translations")), EUITone::Warning);
        LUILibrary::SameLine();
        if (LUILibrary::Button("Save Now", EUIButton::Outline, EUIIcon::Save))
        {
            Translations.SaveMoved();
        }
        LUILibrary::Tooltip("Save Now\nWrites the new names of the texts into the language files. The next translation does it too.");
        return;
    }
    const FStringView Saved = Translations.HasEdits() ? "Saving\xE2\x80\xA6" : "All changes saved";
    const FStringView Read = Translations.IsReading() ? "Reading the texts\xE2\x80\xA6" : "Texts read from code, scenes, prefabs, data and widgets";
    LUILibrary::TextClipped(FString::Format("{} \xC2\xB7 {}", Saved, Read), LUILibrary::GetAvailableSize().X, EUITone::Faint);
}
