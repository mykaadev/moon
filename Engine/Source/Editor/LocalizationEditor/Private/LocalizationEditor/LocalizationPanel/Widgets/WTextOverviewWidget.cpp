#include "LocalizationEditor/LocalizationPanel/Widgets/WTextOverviewWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationPanelLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Libraries/LTextPlacesLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WAddLanguageDialogWidget.h"
#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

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

void WTextOverviewWidget::Draw(FLocalizationPanelData& Data, const MTranslations& Translations, IEditorContext& Editor, float Height)
{
    LUILibrary::BeginRegion("Localization.Overview", FVector2(LUILibrary::GetAvailableSize().X, Height));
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
        const float Row = LUILibrary::GetTableHeight(2, false) - LUILibrary::GetTableHeight(1, false);
        const float Below = Row * 3.0f + (Problems > 0 ? LUILibrary::GetTableHeight(LMathLibrary::Min(Problems, ShownProblems)) + Row : 0.0f);
        const int32 Rows = Translations.Find(Data.Query.Language)->Status.Coverage.Num();
        const float Room = LUILibrary::GetAvailableSize().Y - Below;
        DrawTable(Data, Translations, LMathLibrary::Clamp(LUILibrary::GetTableHeight(Rows), LUILibrary::GetTableHeight(4), LMathLibrary::Max(LUILibrary::GetTableHeight(4), Room)));
        LUILibrary::Space(8.0f);
        DrawLegend();
        LUILibrary::TextInFont("Click a bar to see its texts.", EUIFont::Small, EUITone::Faint);
    }
    if (Problems > 0)
    {
        LUILibrary::Space(8.0f);
        DrawProblems(Data, Translations, Editor);
    }
    LUILibrary::EndRegion();
}

void WTextOverviewWidget::DrawStart(FLocalizationPanelData& Data, const MTranslations& Translations)
{
    // Nobody can tell the language of a file that was never read, so there may be one
    const FTranslationFile* const Damaged = Translations.GetLanguages().FindByPredicate([](const FTranslationFile& File)
    {
        return File.Language.Code.IsEmpty();
    });
    LUILibrary::Space(12.0f);
    LUILibrary::BeginRegion("Localization.Start", FVector2(LMathLibrary::Min(LUILibrary::Scaled(StartWidth), LUILibrary::GetAvailableSize().X), LUILibrary::Scaled(190.0f)));
    if (Data.Query.Language.IsEmpty() && Damaged != nullptr)
    {
        LUILibrary::Heading(FString::Format("{} cannot be read", Damaged->Title));
        LUILibrary::TextWrapped("It is the file of a language. Repair it, and its translations show here.", EUITone::Muted);
        LUILibrary::Space(4.0f);
        LUILibrary::TextWrapped(Damaged->Problem, EUITone::Error);
    }
    else if (Translations.GetTexts().Texts.IsEmpty())
    {
        LUILibrary::Heading("No texts for players yet");
        LUILibrary::TextWrapped("The words of a widget are found by themselves. In code, write a text as below, and mark a property that players read with Localized.", EUITone::Muted);
        LUILibrary::Space(4.0f);
        LUILibrary::TextMono("MTEXT(\"Hud.CoinsFound\", \"You found {Count} coins\")", EUITone::Code);
        LUILibrary::TextMono("MPROPERTY(EditAnywhere, Localized(\"Items.Names\"))", EUITone::Code);
    }
    else
    {
        LUILibrary::Heading("The project has one language");
        LUILibrary::TextWrapped(FString::Format("Players read its {} as they are written. Add a language, and this window shows what is left to translate.",
            FString::FormatCount(Translations.GetTexts().Texts.Num(), "text", "texts")), EUITone::Muted);
    }
    if (Data.Query.Language.IsEmpty() && Damaged == nullptr)
    {
        LUILibrary::Space(8.0f);
        if (LUILibrary::Button("Add Language##Start", EUIButton::Primary, EUIIcon::Plus))
        {
            WAddLanguageDialogWidget::Open(Data);
        }
        LUILibrary::Tooltip("Add Language\nMakes the file that holds the translations of one language.");
    }
    LUILibrary::EndRegion();
}

void WTextOverviewWidget::DrawTable(FLocalizationPanelData& Data, const MTranslations& Translations, float Height)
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
    const float Room = LUILibrary::GetAvailableSize().X / LUILibrary::Scaled(1.0f) - CategoryWidth - CountWidth - LeftWidth;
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
    if (LUILibrary::BeginTable("Localization.Categories", Columns, Height))
    {
        for (int32 Row = 0; Row < Languages[0]->Status.Coverage.Num(); ++Row)
        {
            DrawRow(Languages, Row, Query);
        }
        LUILibrary::EndTable();
    }
    if (Query.IsSet())
    {
        LLocalizationPanelLibrary::ShowTexts(Data, *Query);
    }
}

void WTextOverviewWidget::DrawRow(TArrayView<const FTranslationFile* const> Languages, int32 Row, TOptional<FTextQuery>& OutQuery)
{
    LUILibrary::TableRow();
    if (!LUILibrary::IsRowVisible())
    {
        return;
    }
    const FTextCoverage& Any = Languages[0]->Status.Coverage[Row];
    const int32 Depth = Any.Category.IsEmpty() ? 0 : Any.Category.Split(".").Num();
    const FString Name = Any.Category.IsEmpty() ? FString("All texts") : Any.Category.Mid(Any.Category.FindLast(".") + 1);
    LUILibrary::TableColumn();
    LUILibrary::AlignToFields();
    LUILibrary::IndentGuides(Depth, LevelStep);
    LUILibrary::Indent(static_cast<float>(Depth) * LevelStep);
    LUILibrary::TextInFont(Name, Depth < 2 ? EUIFont::Strong : EUIFont::Text);
    LUILibrary::Unindent(static_cast<float>(Depth) * LevelStep);
    LUILibrary::TableColumn();
    LUILibrary::AlignToFields();
    LUILibrary::Text(FString::GroupDigits(Any.Texts), EUITone::Faint);
    int32 Left = 0;
    for (const FTranslationFile* const File : Languages)
    {
        const FTextCoverage& Coverage = File->Status.Coverage[Row];
        Left += LTextListsLibrary::CountLeft(Coverage);
        LUILibrary::TableColumn();
        const WUICanvasWidget Canvas(FString::Format("Bar.{}.{}", File->Language.Code, Row), FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::GetFieldHeight()));
        const FVector2 Size = Canvas.GetSize();
        const float Middle = Size.Y * 0.5f;
        const float Thick = LUILibrary::Scaled(BarHeight) * 0.5f;
        const float End = Size.X - LUILibrary::Scaled(PercentWidth);
        const TOptional<ETextFilter> Filter = DrawBar(Canvas, FVector2(0.0f, Middle - Thick), FVector2(End - LUILibrary::Scaled(4.0f), Middle + Thick), Coverage, File->GetName());
        const FString Percent = FString::Format("{} %", Coverage.GetPercent());
        Canvas.Text(FVector2(Size.X - LUILibrary::MeasureText(Percent), Middle - LUILibrary::GetLineHeight(EUIFont::Text) * 0.5f), Percent,
            Coverage.GetPercent() == 100 ? LUILibrary::GetStyle().Colors.Ok : LUILibrary::GetStyle().Colors.TextMuted);
        if (Filter.IsSet() && Canvas.WasClicked())
        {
            FTextQuery Query;
            Query.Language = File->Language.Code;
            Query.Category = Coverage.Category;
            Query.Filter = *Filter;
            OutQuery = Query;
        }
    }
    LUILibrary::TableColumn();
    LUILibrary::AlignToFields();
    LUILibrary::Text(Left == 0 ? FString("Done") : FString::FormatCount(Left, "translation", "translations"), EUITone::Faint);
}

TOptional<ETextFilter> WTextOverviewWidget::DrawBar(const WUICanvasWidget& Canvas, FVector2 Min, FVector2 Max, const FTextCoverage& Coverage, FStringView Language)
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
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
    LUILibrary::Tooltip(FString::Format("{}{}{}\n{}. Click to see those under the mouse.", Language, Coverage.Category.IsEmpty() ? "" : ": ", Coverage.Category, GetCounts(Coverage)));
    static constexpr ETextFilter Filters[] = {ETextFilter::All, ETextFilter::Changed, ETextFilter::Wrong, ETextFilter::Missing};
    return Filters[Over];
}

FString WTextOverviewWidget::GetCounts(const FTextCoverage& Coverage)
{
    return FString::Format("{} translated, {} changed, {} wrong, {} missing", FString::GroupDigits(Coverage.Translated), FString::GroupDigits(Coverage.Changed),
        FString::GroupDigits(Coverage.Wrong), FString::GroupDigits(Coverage.Missing));
}

void WTextOverviewWidget::DrawLegend()
{
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FColor Dots[] = {Colors.Ok, Colors.Warning, Colors.Error, Colors.TextDim};
    static constexpr FStringView Words[] = {"Translated", "The source text changed", "Something is wrong", "Missing"};
    LUILibrary::Text("Bars:", EUITone::Faint);
    for (int32 Index = 0; Index < GetArrayCount(Words); ++Index)
    {
        LUILibrary::SameLine(14.0f);
        LUILibrary::Dot(Dots[Index]);
        LUILibrary::SameLine(5.0f);
        LUILibrary::Text(Words[Index], EUITone::Muted);
    }
}

void WTextOverviewWidget::DrawProblems(FLocalizationPanelData& Data, const MTranslations& Translations, IEditorContext& Editor)
{
    const FProjectTexts& Texts = Translations.GetTexts();
    const int32 Count = Texts.Problems.Num() + Texts.Unknown.Num();
    LUILibrary::SectionLabel(FString::Format("To look at in the texts \xC2\xB7 {}", Count));
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Problem", 2.0f), FUIColumn::Stretched("Where"), FUIColumn::Fixed("##Open", 110.0f)};
    if (!LUILibrary::BeginTable("Localization.Problems", Columns, LUILibrary::GetTableHeight(LMathLibrary::Min(Count, ShownProblems))))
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
    LUILibrary::EndTable();
}

void WTextOverviewWidget::DrawProblem(FLocalizationPanelData& Data, IEditorContext& Editor, int32 Row, FStringView Message, const FTextPlace& Place)
{
    LUILibrary::TableRow();
    if (!LUILibrary::IsRowVisible())
    {
        return;
    }
    const MUIIdScope Scope(FString::Format("Problem.{}", Row));
    LUILibrary::TableColumn();
    LUILibrary::AlignToFields();
    LUILibrary::TextClipped(Message, LUILibrary::GetAvailableSize().X, EUITone::Warning);
    LUILibrary::Tooltip(Message);
    const FTextPlaceView View = LTextPlacesLibrary::Describe(Place, Editor.GetApplication().GetSubsystem<MAssetRegistry>());
    const FString Where = View.Detail.IsEmpty() ? View.Title : FString::Format("{}, {}", View.Title, View.Detail);
    LUILibrary::TableColumn();
    LUILibrary::AlignToFields();
    LUILibrary::TextClipped(Where, LUILibrary::GetAvailableSize().X, EUITone::Muted);
    LUILibrary::TableColumn();
    if (!View.Button.IsEmpty() && LUILibrary::Button(View.Button, EUIButton::Ghost))
    {
        LLocalizationPanelLibrary::Tell(LTextPlacesLibrary::Open(Data, Editor, Place));
    }
}
