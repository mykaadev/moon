#include "LocalizationPanel/UI/STextOverview.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "EditorContext/MEditorContext.h"
#include "LocalizationPanel/Library/FLocalizationPanel.h"
#include "LocalizationPanel/Library/FTextPlaces.h"
#include "LocalizationPanel/UI/SAddLanguageDialog.h"
#include "TextLists/Library/FTextLists.h"
#include "Translations/MTranslations.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

// The sizes of the table, in UI pixels
static constexpr float CategoryWidth = 190.0f;
static constexpr float CountWidth = 60.0f;
static constexpr float LeastLanguageWidth = 130.0f;
static constexpr float LeftWidth = 130.0f;
static constexpr float LevelStep = 14.0f;
static constexpr float PercentWidth = 42.0f;
static constexpr float BarHeight = 5.0f;

// The widest the words of an empty window get, and the most rows of problems before they scroll, in UI pixels
static constexpr float StartWidth = 460.0f;
static constexpr int32 ShownProblems = 5;

void STextOverview::Draw(FLocalizationPanelData& Data, const MTranslations& Translations, MEditorContext& Editor, float Height)
{
    SUI::BeginRegion("Localization.Overview", FVector2(SUI::GetAvailableSize().X, Height));
    const FProjectTexts& Texts = Translations.GetTexts();
    const bool bLanguages = !Data.Query.Language.IsEmpty();
    const int32 Problems = Texts.Problems.Num() + Texts.Unknown.Num();
    if (Texts.Texts.IsEmpty() || !bLanguages)
    {
        DrawStart(Data, Translations);
    }
    else
    {
        // The table is as tall as its rows, and gives way to what is below it
        const float Row = SUI::GetTableHeight(2, false) - SUI::GetTableHeight(1, false);
        const float Below = Row * 3.0f + (Problems > 0 ? SUI::GetTableHeight(FMath::Min(Problems, ShownProblems)) + Row : 0.0f);
        const int32 Rows = Translations.Find(Data.Query.Language)->Status.Coverage.Num();
        const float Room = SUI::GetAvailableSize().Y - Below;
        DrawTable(Data, Translations, FMath::Clamp(SUI::GetTableHeight(Rows), SUI::GetTableHeight(4), FMath::Max(SUI::GetTableHeight(4), Room)));
        SUI::Space(8.0f);
        DrawLegend();
        SUI::TextInFont("Click a bar to see its texts.", EUIFont::Small, EUITone::Faint);
    }
    if (Problems > 0)
    {
        SUI::Space(8.0f);
        DrawProblems(Data, Translations, Editor);
    }
    SUI::EndRegion();
}

void STextOverview::DrawStart(FLocalizationPanelData& Data, const MTranslations& Translations)
{
    // Nobody can tell the language of a file that was never read, so there may be one
    const FTranslationFile* const Damaged = Translations.GetLanguages().FindByPredicate([](const FTranslationFile& File)
    {
        return File.Language.Code.IsEmpty();
    });
    SUI::Space(12.0f);
    SUI::BeginRegion("Localization.Start", FVector2(FMath::Min(SUI::Scaled(StartWidth), SUI::GetAvailableSize().X), SUI::Scaled(190.0f)));
    if (Data.Query.Language.IsEmpty() && Damaged != nullptr)
    {
        SUI::Heading(FString::Format("{} cannot be read", Damaged->Title));
        SUI::TextWrapped("It is the file of a language. Repair it, and its translations show here.", EUITone::Muted);
        SUI::Space(4.0f);
        SUI::TextWrapped(Damaged->Problem, EUITone::Error);
    }
    else if (Translations.GetTexts().Texts.IsEmpty())
    {
        SUI::Heading("No texts for players yet");
        SUI::TextWrapped("The words of a widget are found by themselves. In code, write a text as below, and mark a property that players read with Localized.", EUITone::Muted);
        SUI::Space(4.0f);
        SUI::TextMono("MTEXT(\"Hud.CoinsFound\", \"You found {Count} coins\")", EUITone::Code);
        SUI::TextMono("MPROPERTY(EditAnywhere, Localized(\"Items.Names\"))", EUITone::Code);
    }
    else
    {
        SUI::Heading("The project has one language");
        SUI::TextWrapped(FString::Format("Players read its {} as they are written. Add a language, and this window shows what is left to translate.",
            FString::FormatCount(Translations.GetTexts().Texts.Num(), "text", "texts")), EUITone::Muted);
    }
    if (Data.Query.Language.IsEmpty() && Damaged == nullptr)
    {
        SUI::Space(8.0f);
        if (SUI::Button("Add Language##Start", EUIButton::Primary, EUIIcon::Plus))
        {
            SAddLanguageDialog::Open(Data);
        }
        SUI::Tooltip("Add Language\nMakes the file that holds the translations of one language.");
    }
    SUI::EndRegion();
}

void STextOverview::DrawTable(FLocalizationPanelData& Data, const MTranslations& Translations, float Height)
{
    TArray<const FTranslationFile*> Languages;
    for (const FTranslationFile& File : Translations.GetLanguages())
    {
        if (File.IsLanguage())
        {
            Languages.Add(&File);
        }
    }

    // Many languages scroll sideways beside the categories
    const float Room = SUI::GetAvailableSize().X / SUI::Scaled(1.0f) - CategoryWidth - CountWidth - LeftWidth;
    const bool bRoom = Room >= (LeastLanguageWidth + 16.0f) * static_cast<float>(Languages.Num());
    TArray<FString> Names;
    for (const FTranslationFile* const File : Languages)
    {
        Names.Add(FString::Format("{}##{}", File->GetName(), File->Language.Code));
    }
    TArray<FUIColumn> Columns = {FUIColumn::Fixed("Category", CategoryWidth), FUIColumn::Fixed("Texts", CountWidth)};
    for (const FString& Name : Names)
    {
        Columns.Add(bRoom ? FUIColumn::Stretched(Name) : FUIColumn::Fixed(Name, LeastLanguageWidth));
    }
    Columns.Add(FUIColumn::Fixed("Left to do", LeftWidth));
    TOptional<FTextQuery> Query;
    if (SUI::BeginTable("Localization.Categories", Columns, Height))
    {
        for (int32 Row = 0; Row < Languages[0]->Status.Coverage.Num(); ++Row)
        {
            DrawRow(Languages, Row, Query);
        }
        SUI::EndTable();
    }
    if (Query.IsSet())
    {
        FLocalizationPanel::ShowTexts(Data, *Query);
    }
}

void STextOverview::DrawRow(TArrayView<const FTranslationFile* const> Languages, int32 Row, TOptional<FTextQuery>& OutQuery)
{
    SUI::TableRow();
    if (!SUI::IsRowVisible())
    {
        return;
    }
    const FTextCoverage& Any = Languages[0]->Status.Coverage[Row];
    const int32 Depth = Any.Category.IsEmpty() ? 0 : Any.Category.Split(".").Num();
    const FString Name = Any.Category.IsEmpty() ? FString("All texts") : Any.Category.Mid(Any.Category.FindLast(".") + 1);
    SUI::TableColumn();
    SUI::AlignToFields();
    SUI::IndentGuides(Depth, LevelStep);
    SUI::Indent(static_cast<float>(Depth) * LevelStep);
    SUI::TextInFont(Name, Depth < 2 ? EUIFont::Strong : EUIFont::Text);
    SUI::Unindent(static_cast<float>(Depth) * LevelStep);
    SUI::TableColumn();
    SUI::AlignToFields();
    SUI::Text(FString::GroupDigits(Any.Texts), EUITone::Faint);
    int32 Left = 0;
    for (const FTranslationFile* const File : Languages)
    {
        const FTextCoverage& Coverage = File->Status.Coverage[Row];
        Left += FTextLists::CountLeft(Coverage);
        SUI::TableColumn();
        const SUICanvas Canvas(FString::Format("Bar.{}.{}", File->Language.Code, Row), FVector2(SUI::GetAvailableSize().X, SUI::GetFieldHeight()));
        const FVector2 Size = Canvas.GetSize();
        const float Middle = Size.Y * 0.5f;
        const float Thick = SUI::Scaled(BarHeight) * 0.5f;
        const float End = Size.X - SUI::Scaled(PercentWidth);
        const TOptional<ETextFilter> Filter = DrawBar(Canvas, FVector2(0.0f, Middle - Thick), FVector2(End - SUI::Scaled(4.0f), Middle + Thick), Coverage, File->GetName());
        const FString Percent = FString::Format("{} %", Coverage.GetPercent());
        Canvas.Text(FVector2(Size.X - SUI::MeasureText(Percent), Middle - SUI::GetLineHeight(EUIFont::Text) * 0.5f), Percent,
            Coverage.GetPercent() == 100 ? SUI::GetStyle().Colors.Ok : SUI::GetStyle().Colors.TextMuted);
        if (Filter.IsSet() && Canvas.WasClicked())
        {
            FTextQuery Query;
            Query.Language = File->Language.Code;
            Query.Category = Coverage.Category;
            Query.Filter = *Filter;
            OutQuery = Query;
        }
    }
    SUI::TableColumn();
    SUI::AlignToFields();
    SUI::Text(Left == 0 ? FString("Done") : FString::FormatCount(Left, "translation", "translations"), EUITone::Faint);
}

TOptional<ETextFilter> STextOverview::DrawBar(const SUICanvas& Canvas, FVector2 Min, FVector2 Max, const FTextCoverage& Coverage, FStringView Language)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FUIBarPart Parts[] = {
        FUIBarPart(static_cast<float>(Coverage.Translated), Colors.Ok),
        FUIBarPart(static_cast<float>(Coverage.Changed), Colors.Warning),
        FUIBarPart(static_cast<float>(Coverage.Wrong), Colors.Error),
    };
    const int32 Over = Canvas.PartBar(Min, Max, Parts, static_cast<float>(Coverage.Texts));
    if (Over == IndexNone)
    {
        return {};
    }
    SUI::Tooltip(FString::Format("{}{}{}\n{}. Click to see those under the mouse.", Language, Coverage.Category.IsEmpty() ? "" : ": ", Coverage.Category, GetCounts(Coverage)));
    static constexpr ETextFilter Filters[] = {ETextFilter::All, ETextFilter::Changed, ETextFilter::Wrong, ETextFilter::Missing};
    return Filters[Over];
}

FString STextOverview::GetCounts(const FTextCoverage& Coverage)
{
    return FString::Format("{} translated, {} changed, {} wrong, {} missing", FString::GroupDigits(Coverage.Translated), FString::GroupDigits(Coverage.Changed),
        FString::GroupDigits(Coverage.Wrong), FString::GroupDigits(Coverage.Missing));
}

void STextOverview::DrawLegend()
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FColor Dots[] = {Colors.Ok, Colors.Warning, Colors.Error, Colors.TextDim};
    static constexpr FStringView Words[] = {"Translated", "The source text changed", "Something is wrong", "Missing"};
    SUI::Text("Bars:", EUITone::Faint);
    for (int32 Index = 0; Index < GetArrayCount(Words); ++Index)
    {
        SUI::SameLine(14.0f);
        SUI::Dot(Dots[Index]);
        SUI::SameLine(5.0f);
        SUI::Text(Words[Index], EUITone::Muted);
    }
}

void STextOverview::DrawProblems(FLocalizationPanelData& Data, const MTranslations& Translations, MEditorContext& Editor)
{
    const FProjectTexts& Texts = Translations.GetTexts();
    const int32 Count = Texts.Problems.Num() + Texts.Unknown.Num();
    SUI::SectionLabel(FString::Format("To look at in the texts \xC2\xB7 {}", Count));
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Problem", 2.0f), FUIColumn::Stretched("Where"), FUIColumn::Fixed("##Open", 110.0f)};
    if (!SUI::BeginTable("Localization.Problems", Columns, SUI::GetTableHeight(FMath::Min(Count, ShownProblems))))
    {
        return;
    }
    for (int32 Index = 0; Index < Texts.Problems.Num(); ++Index)
    {
        DrawProblem(Data, Editor, Index, Texts.Problems[Index].Message, Texts.Problems[Index].Place);
    }
    for (int32 Index = 0; Index < Texts.Unknown.Num(); ++Index)
    {
        DrawProblem(Data, Editor, Texts.Problems.Num() + Index,
            FString::Format("\"{}\" is of a type that no module has now, so it may be a text for players.", Texts.Unknown[Index].Words), Texts.Unknown[Index].Place);
    }
    SUI::EndTable();
}

void STextOverview::DrawProblem(FLocalizationPanelData& Data, MEditorContext& Editor, int32 Row, FStringView Message, const FTextPlace& Place)
{
    SUI::TableRow();
    if (!SUI::IsRowVisible())
    {
        return;
    }
    const SUIIdScope Scope(FString::Format("Problem.{}", Row));
    SUI::TableColumn();
    SUI::AlignToFields();
    SUI::TextClipped(Message, SUI::GetAvailableSize().X, EUITone::Warning);
    SUI::Tooltip(Message);
    const FTextPlaceView View = FTextPlaces::Describe(Place, Editor.GetApplication().GetSubsystem<MAssetRegistry>());
    const FString Where = View.Detail.IsEmpty() ? View.Title : FString::Format("{}, {}", View.Title, View.Detail);
    SUI::TableColumn();
    SUI::AlignToFields();
    SUI::TextClipped(Where, SUI::GetAvailableSize().X, EUITone::Muted);
    SUI::TableColumn();
    if (!View.Button.IsEmpty() && SUI::Button(View.Button, EUIButton::Ghost))
    {
        FLocalizationPanel::Tell(FTextPlaces::Open(Data, Editor, Place));
    }
}
