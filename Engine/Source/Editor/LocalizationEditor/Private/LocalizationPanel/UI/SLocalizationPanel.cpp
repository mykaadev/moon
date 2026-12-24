#include "LocalizationPanel/UI/SLocalizationPanel.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "EditorContext/MEditorContext.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "FileSystem/MFileWatcher.h"
#include "GameUI/MWidgetTypes.h"
#include "Jobs/MJobSystem.h"
#include "Localization/Data/FTextSettings.h"
#include "Localization/Library/FTestLanguage.h"
#include "Localization/MLocalization.h"
#include "LocalizationPanel/Library/FLocalizationCommands.h"
#include "LocalizationPanel/Library/FLocalizationPanel.h"
#include "LocalizationPanel/Library/FTextPlaces.h"
#include "LocalizationPanel/UI/SAddLanguageDialog.h"
#include "LocalizationPanel/UI/STextBrowser.h"
#include "LocalizationPanel/UI/STextOverview.h"
#include "Settings/MSettings.h"
#include "TextLists/Library/FTextLists.h"
#include "UI/Data/FUIPanelDesc.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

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

SLocalizationPanel::SLocalizationPanel(MEditorContext& InEditor)
    : MEditorTool(InEditor)
    , Editor(InEditor)
    , Translations(InEditor.GetApplication().GetSubsystem<MAssetRegistry>(), InEditor.GetApplication().GetComponentTypes(), InEditor.GetApplication().GetSubsystem<MJobSystem>())
    , Fits(InEditor.GetApplication().GetSubsystem<MAssetRegistry>(), InEditor.GetApplication().GetRegistries().GetRegistry<MWidgetTypes>(), InEditor.GetApplication().GetUI())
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
        const FTranslationFile* const Shown = FLocalizationPanel::FindShown(Data, Translations);
        return Shown != nullptr ? FTextLists::CountLeft(Shown->Status.Coverage[0]) : 0;
    };
    Panel.GetTooltip = [this]()
    {
        return GetTooltip();
    };
    RegisterPanel(MoveTemp(Panel));
    FLocalizationCommands::Register(*this, Data, Translations, Editor);
    const FString Content = FPath::Normalize(Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetContentDirectory());
    const FString Source = FPath::Combine(FPath::GetDirectory(Content), "Source");
    if (FFileSystem::IsDirectory(Source))
    {
        TResult<TUniquePtr<MFileWatcher>> Watcher = MFileWatcher::Create(Source);
        FLocalizationPanel::Tell(Watcher.IsError() ? TResult<void>(Watcher.GetError()) : TResult<void>());
        Code = Watcher.IsOk() ? Watcher.StealValue() : TUniquePtr<MFileWatcher>();
    }
}

SLocalizationPanel::~SLocalizationPanel() = default;

void SLocalizationPanel::Update()
{
    MApplication& Application = Editor.GetApplication();
    Translations.SetSourceLanguage(Application.GetSubsystem<MSettings>().GetSettings<FTextSettings>().SourceLanguage);
    if (Code.IsValid() && !Code->Poll().IsEmpty())
    {
        Translations.Refresh();
    }
    Translations.Update(static_cast<float>(FSystem::GetSecondsSince(UpdatedAt)));
    UpdatedAt = FSystem::GetMonotonicNanoseconds();
    for (const FString& Message : Translations.TakeMessages())
    {
        SUI::Notify(EUINotify::Warning, Message);
    }
    FTextPlaces::Update(Data, Editor);
}

FString SLocalizationPanel::GetTooltip() const
{
    const FTranslationFile* const Shown = FLocalizationPanel::FindShown(Data, Translations);
    if (Shown == nullptr)
    {
        return FString("Localization");
    }
    const int32 Left = FTextLists::CountLeft(Shown->Status.Coverage[0]);
    return Left == 0 ? FString::Format("Localization\nEverything is translated into {}.", Shown->GetName())
                     : FString::Format("Localization\n{} left to do in {}.", FString::FormatCount(Left, "text is", "texts are"), Shown->GetName());
}

void SLocalizationPanel::DrawOverlay()
{
    SAddLanguageDialog::Draw(Data, Translations);
}

void SLocalizationPanel::Draw()
{
    FLocalizationPanel::Update(Data, Translations);
    RunKeys();
    const bool bCards = !ShowsTexts() || DoCardsFit(SUI::GetAvailableSize().X);
    DrawBar(bCards);
    if (Translations.IsReady() && bCards)
    {
        DrawCards();
    }
    SUI::Separator();
    const float Status = SUI::GetFieldHeight() + SUI::GetItemSpacing().Y * 2.0f + 1.0f;
    const float Height = FMath::Max(SUI::GetAvailableSize().Y - Status, SUI::Scaled(80.0f));
    if (!Translations.IsReady())
    {
        SUI::BeginRegion("Localization.Reading", FVector2(SUI::GetAvailableSize().X, Height));
        SUI::Text("Reading the texts of the project\xE2\x80\xA6", EUITone::Faint);
        SUI::EndRegion();
    }
    else if (ShowsTexts())
    {
        STextBrowser::Draw(Data, Translations, Fits, Editor, Height);
    }
    else
    {
        STextOverview::Draw(Data, Translations, Editor, Height);
    }
    DrawStatus();
}

void SLocalizationPanel::RunKeys()
{
    if (!SUI::IsPanelFocused())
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
        SUI::HoldShortcut(Keys);
        if (SUI::IsShortcutPressed(Keys, Data.bTyping))
        {
            FLocalizationPanel::MoveStep(Data, Translations, Keys == "Ctrl Z");
        }
    }
    if (!Data.bTexts)
    {
        return;
    }
    if (SUI::IsShortcutPressed("Ctrl Enter", true))
    {
        FLocalizationPanel::PickNextLeft(Data, Translations);
    }
    if (SUI::IsShortcutPressed("Alt Down", true))
    {
        FLocalizationPanel::Pick(Data, FTextLists::FindBeside(Data.List, Data.Picked, 1), true);
    }
    if (SUI::IsShortcutPressed("Alt Up", true))
    {
        FLocalizationPanel::Pick(Data, FTextLists::FindBeside(Data.List, Data.Picked, -1), true);
    }
}

void SLocalizationPanel::DrawBar(bool bCards)
{
    static constexpr FStringView Views[] = {"Overview", "Texts"};
    static constexpr FStringView Tooltips[] = {"Overview\nHow much is translated in each language.", "Texts\nEvery text with its translation in one language."};
    int32 View = Data.bTexts ? 1 : 0;
    if (SUI::Segmented("Localization.View", Views, View, Tooltips))
    {
        Data.bTexts = View == 1;
        Data.bReveal = true;
    }
    const FString Preview = FString::Format("Preview: {} {}", FLocalizationPanel::GetShownLanguage(Editor), SUI::IconText(EUIIcon::ChevronDown));
    const float Gap = SUI::GetItemSpacing().X;
    const float Buttons = SUI::GetButtonWidth(Preview) + SUI::GetButtonWidth("Add Language", EUIIcon::Plus) + Gap;
    const float Search = SUI::Scaled(SearchWidth) + SUI::GetSegmentedWidth(Filters) + SUI::MeasureText("20,000 texts") + Gap * 4.0f;
    SUI::SameLine();
    const bool bButtonsFit = SUI::GetAvailableSize().X >= Buttons;
    const bool bOneRow = SUI::GetAvailableSize().X >= Buttons + Search;
    if (ShowsTexts() && bOneRow)
    {
        DrawSearch();
        SUI::SameLine();
    }
    if (!bButtonsFit)
    {
        SUI::Space(0.0f);
    }
    SUI::AlignRight(FMath::Min(Buttons, SUI::GetAvailableSize().X));
    DrawPreview(Preview);
    SUI::SameLine();
    if (SUI::Button("Add Language", EUIButton::Outline, EUIIcon::Plus))
    {
        SAddLanguageDialog::Open(Data);
    }
    SUI::Tooltip("Add Language\nMakes the file that holds the translations of one language.");
    if (!bCards)
    {
        DrawLanguageMenu();
        SUI::SameLine();
        if (bOneRow || SUI::GetAvailableSize().X < SUI::Scaled(LeastSearchWidth) + SUI::GetSegmentedWidth(Filters) + Gap)
        {
            SUI::Space(0.0f);
        }
    }
    if (ShowsTexts() && !bOneRow)
    {
        DrawSearch();
    }
}

void SLocalizationPanel::DrawSearch()
{
    const float Room = SUI::GetAvailableSize().X - SUI::GetSegmentedWidth(Filters) - SUI::GetItemSpacing().X;
    SUI::SetNextWidth(FMath::Clamp(Room, SUI::Scaled(LeastSearchWidth), SUI::Scaled(SearchWidth)));
    (void)SUI::SearchBox("Localization.Search", Data.Query.Search, "Search texts, translations and keys");
    SUI::SameLine();
    int32 Filter = static_cast<int32>(Data.Query.Filter);
    if (SUI::Segmented("Localization.Filter", Filters, Filter))
    {
        Data.Query.Filter = static_cast<ETextFilter>(Filter);
    }
    const FString Count = FString::FormatCount(Data.List.Ids.Num(), "text", "texts");
    SUI::SameLine();
    if (SUI::GetAvailableSize().X < SUI::MeasureText(Count))
    {
        SUI::Space(0.0f);
        return;
    }
    SUI::AlignToFields();
    SUI::Text(Count, EUITone::Faint);
}

void SLocalizationPanel::DrawPreview(const FString& Label)
{
    const bool bPreviewing = FLocalizationPanel::IsPreviewing(Editor);
    if (SUI::Button(FString::Format("{}###Preview", Label), bPreviewing ? EUIButton::Secondary : EUIButton::Outline))
    {
        SUI::OpenPopupMenu("Localization.Preview");
    }
    SUI::Tooltip("Preview\nThe language in which the scene and the game show here. It changes no setting and ends with the editor.");
    if (!SUI::BeginPopupMenu("Localization.Preview"))
    {
        return;
    }
    const MLocalization& Localization = Editor.GetApplication().GetSubsystem<MLocalization>();
    TOptional<FString> Wanted;
    for (const FLanguageInfo& Info : Localization.GetLanguages())
    {
        const SUIIdScope Scope(Info.Code);
        if (SUI::MenuItem(FLocalizationPanel::GetName(Info), "", Info.Code == Localization.GetLanguage()))
        {
            Wanted = Info.Code;
        }
    }
    if (SUI::MenuItem("Test language", "", Localization.GetLanguage() == FTestLanguage::Code))
    {
        Wanted = FString(FTestLanguage::Code);
    }
    SUI::Separator();
    if (SUI::MenuItem("Stop Preview", "", false, bPreviewing))
    {
        Wanted = FString();
    }
    SUI::EndPopupMenu();
    if (Wanted.IsSet())
    {
        FLocalizationPanel::Tell(FLocalizationPanel::Preview(Editor, *Wanted));
    }
}

bool SLocalizationPanel::DoCardsFit(float Room) const
{
    // One for each language, the source language and the test language
    const float Cards = static_cast<float>(Translations.GetLanguages().Num() + 2);
    return Room >= Cards * SUI::Scaled(CardWidth) + (Cards - 1.0f) * SUI::GetItemSpacing().X;
}

void SLocalizationPanel::DrawCards()
{
    const int32 PerRow = FMath::Max(1, static_cast<int32>((SUI::GetAvailableSize().X + SUI::GetItemSpacing().X) / (SUI::Scaled(CardWidth) + SUI::GetItemSpacing().X)));
    FLanguageCard Source;
    Source.Id = "Source";
    Source.Name = Translations.GetSourceName();
    Source.Detail = "source";
    (void)DrawCard(Source,
        FString::Format("{} in {}", FString::FormatCount(Translations.GetTexts().Texts.Num(), "text", "texts"),
            FString::FormatCount(Translations.GetCategoryCount(), "category", "categories")));
    SUI::Tooltip("The language in which the texts of the project are written. Its file holds the notes for translators.");
    int32 Count = 1;
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        if (Count % PerRow != 0)
        {
            SUI::SameLine();
        }
        DrawLanguageCard(File);
        ++Count;
    }
    if (Count % PerRow != 0)
    {
        SUI::SameLine();
    }
    FLanguageCard Test;
    Test.Id = "Test";
    Test.Name = "Test language";
    Test.bPicked = Editor.GetApplication().GetSubsystem<MLocalization>().GetLanguage() == FTestLanguage::Code;
    Test.Detail = Test.bPicked ? "showing now" : "made by itself";
    Test.bClickable = true;
    if (DrawCard(Test, FTestLanguage::Translate("Longer text, to find gaps")))
    {
        FLocalizationPanel::Tell(FLocalizationPanel::Preview(Editor, Test.bPicked ? FStringView() : FTestLanguage::Code));
    }
    SUI::Tooltip("Test language\nClick to show the game in it, or to end that. Words without accents cannot be translated yet, and ones that are cut need more room.");
}

bool SLocalizationPanel::DrawCard(const FLanguageCard& Card, const TFunction<void(const SUICanvas&)>& DrawRest)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUICanvas Canvas(FString::Format("Localization.Card.{}", Card.Id), FVector2(SUI::Scaled(CardWidth), SUI::Scaled(CardHeight)));
    const FVector2 Size = Canvas.GetSize();
    const float Padding = SUI::Scaled(CardPadding);
    const float Rounding = SUI::Scaled(4.0f);
    const float Top = SUI::Scaled(CardTop);
    const float DetailWidth = SUI::MeasureText(Card.Detail);
    Canvas.FillRect(FVector2(), Size, Card.bClickable && Canvas.IsHovered() ? Colors.Hover : Colors.Raised, Rounding);
    Canvas.StrokeRect(FVector2(), Size, Card.bPicked ? Colors.Accent : Colors.Line, SUI::Scaled(1.0f), Rounding);
    Canvas.Text(FVector2(Size.X - Padding - DetailWidth, Top), Card.Detail, Card.bStrongDetail ? Colors.Text : Colors.TextFaint);
    {
        const SUIFontScope Font(EUIFont::Strong);
        Canvas.TextInBox(FVector2(Padding, Top), FVector2(Size.X - Padding * 1.5f - DetailWidth, Top + SUI::GetLineHeight(EUIFont::Strong)), Card.Name, Colors.Text);
    }
    DrawRest(Canvas);
    return Canvas.WasClicked();
}

bool SLocalizationPanel::DrawCard(const FLanguageCard& Card, FStringView Line)
{
    return DrawCard(Card, [Line](const SUICanvas& Canvas)
    {
        const SUIFontScope Font(EUIFont::Small);
        const float Padding = SUI::Scaled(CardPadding);
        const float Bottom = Canvas.GetSize().Y - SUI::Scaled(CardTop);
        Canvas.TextInBox(FVector2(Padding, Bottom - SUI::GetLineHeight(EUIFont::Small)), FVector2(Canvas.GetSize().X - Padding, Bottom), Line, SUI::GetStyle().Colors.TextFaint);
    });
}

void SLocalizationPanel::DrawLanguageCard(const FTranslationFile& File)
{
    FLanguageCard Card;
    Card.Id = File.Asset.ToString();
    Card.Name = File.GetName();
    if (!File.IsLanguage())
    {
        const FString Why = File.Twin.IsEmpty() ? File.Problem
                                                : FString::Format("{} is the same language, and the game uses that file. Move the translations there, and delete this one.", File.Twin);
        (void)DrawCard(Card, File.Twin.IsEmpty() ? "cannot be read" : "is there twice");
        SUI::Tooltip(FString::Format("{}\n{}", File.Title, Why));
        return;
    }
    const FTextCoverage& Coverage = File.Status.Coverage[0];
    Card.Detail = FString::Format("{} %", Coverage.GetPercent());
    Card.bStrongDetail = true;
    Card.bPicked = Data.bTexts && File.Language.Code == Data.Query.Language;
    Card.bClickable = true;
    TOptional<ETextFilter> Filter;
    const bool bClicked = DrawCard(Card, [&File, &Coverage, &Filter](const SUICanvas& Canvas)
    {
        const float Padding = SUI::Scaled(CardPadding);
        Filter = STextOverview::DrawBar(Canvas, FVector2(Padding, SUI::Scaled(BarTop)), FVector2(Canvas.GetSize().X - Padding, SUI::Scaled(BarTop + BarHeight)), Coverage, File.GetName());
        DrawCounts(Canvas, File);
    });
    if (!Filter.IsSet())
    {
        // The bar has its own
        SUI::Tooltip(File.Problem.IsEmpty() ? FString::Format("{}\n{}. Click to see its texts.", File.GetName(), STextOverview::GetCounts(Coverage))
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
    FLocalizationPanel::ShowTexts(Data, MoveTemp(Query));
}

void SLocalizationPanel::DrawCounts(const SUICanvas& Canvas, const FTranslationFile& File)
{
    const FTextCoverage& Coverage = File.Status.Coverage[0];
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIFontScope Font(EUIFont::Small);
    const float Line = Canvas.GetSize().Y - SUI::Scaled(CardTop) - SUI::GetLineHeight(EUIFont::Small);
    const float Padding = SUI::Scaled(CardPadding);
    if (!File.bRead || FTextLists::CountLeft(Coverage) == 0)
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
    while (Others.Num() + (Wrong.IsEmpty() ? 0 : 1) > 1 && Padding * 2.0f + SUI::MeasureText(Join() + Wrong) > Canvas.GetSize().X)
    {
        Others.RemoveAt(0);
    }
    Canvas.Text(FVector2(Padding, Line), Join(), Colors.TextFaint);
    Canvas.Text(FVector2(Padding + SUI::MeasureText(Join()), Line), Wrong, Colors.Error);
}

void SLocalizationPanel::DrawLanguageMenu()
{
    const FTranslationFile* const Shown = Translations.Find(Data.Query.Language);
    if (Shown == nullptr)
    {
        return;
    }
    if (SUI::Button(FString::Format("{} {} % {}###Language", Shown->GetName(), Shown->Status.Coverage[0].GetPercent(), SUI::IconText(EUIIcon::ChevronDown)), EUIButton::Outline))
    {
        SUI::OpenPopupMenu("Localization.Language");
    }
    SUI::Tooltip("Language\nThe language to translate into.");
    if (!SUI::BeginPopupMenu("Localization.Language"))
    {
        return;
    }
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        const SUIIdScope Scope(File.Language.Code);
        if (File.IsLanguage()
            && SUI::MenuItem(File.GetName(), FString::Format("{} %", File.Status.Coverage[0].GetPercent()), File.Language.Code == Data.Query.Language))
        {
            Data.Query.Language = File.Language.Code;
        }
    }
    SUI::EndPopupMenu();
}

void SLocalizationPanel::DrawStatus()
{
    SUI::Separator();
    int32 Moved = 0;
    const FTranslationFile* Bad = nullptr;
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        Moved += File.HasEdits() || !File.IsLanguage() ? 0 : File.MovedCount;
        Bad = Bad == nullptr && (!File.Problem.IsEmpty() || !File.Twin.IsEmpty()) ? &File : Bad;
    }
    Bad = Bad == nullptr && !Translations.GetSource().Problem.IsEmpty() ? &Translations.GetSource() : Bad;
    SUI::AlignToFields();
    if (Bad != nullptr)
    {
        // A mistake in a line starts with the file and the line
        FString Words = Bad->Problem.StartsWith(Bad->Title) ? Bad->Problem : FString::Format("{}: {}", Bad->Title, Bad->Problem);
        if (Bad->Problem.IsEmpty())
        {
            Words = FString::Format("{} and {} are the same language. The game uses the first one.", Bad->Twin, Bad->Title);
        }
        SUI::TextClipped(Words.Replace("\n", " "), SUI::GetAvailableSize().X, EUITone::Error);
        SUI::Tooltip(Words);
        return;
    }
    if (Moved > 0)
    {
        SUI::Text(FString::Format("{} went along with the texts. Players see them once the file is saved.", FString::FormatCount(Moved, "translation", "translations")), EUITone::Warning);
        SUI::SameLine();
        if (SUI::Button("Save Now", EUIButton::Outline, EUIIcon::Save))
        {
            Translations.SaveMoved();
        }
        SUI::Tooltip("Save Now\nWrites the new names of the texts into the language files. The next translation does it too.");
        return;
    }
    const FStringView Saved = Translations.HasEdits() ? "Saving\xE2\x80\xA6" : "All changes saved";
    const FStringView Read = Translations.IsReading() ? "Reading the texts\xE2\x80\xA6" : "Texts read from code, scenes, prefabs, data and widgets";
    SUI::TextClipped(FString::Format("{} \xC2\xB7 {}", Saved, Read), SUI::GetAvailableSize().X, EUITone::Faint);
}
