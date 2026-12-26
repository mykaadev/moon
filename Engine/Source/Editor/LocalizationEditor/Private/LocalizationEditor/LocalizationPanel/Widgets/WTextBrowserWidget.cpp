#include "LocalizationEditor/LocalizationPanel/Widgets/WTextBrowserWidget.h"

#include "LocalizationEditor/LocalizationPanel/Libraries/LLocalizationPanelLibrary.h"
#include "LocalizationEditor/LocalizationPanel/Widgets/WTextDetailsWidget.h"
#include "LocalizationEditor/TextLists/Libraries/LTextListsLibrary.h"
#include "LocalizationEditor/Translations/Objects/MTranslations.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUILongListWidget.h"

// The least widths of the columns, in UI pixels. Without room for three, the tree goes; without room for two, the details stand below the list
static constexpr float LeastTree = 130.0f;
static constexpr float LeastList = 280.0f;
static constexpr float LeastDetails = 250.0f;

// The list shows the key or the category from this width on, in UI pixels
static constexpr float LeastForKeys = 460.0f;
static constexpr float KeyWidth = 150.0f;

// How far each level of the tree stands to the right, in UI pixels
static constexpr float LevelStep = 14.0f;

void WTextBrowserWidget::Draw(FLocalizationPanelData& Data, MTranslations& Translations, MTextFits& Fits, IEditorContext& Editor, float Height)
{
    const FTranslationFile& File = *Translations.Find(Data.Query.Language);
    const float Room = LUILibrary::GetAvailableSize().X;
    const float Gap = LUILibrary::GetItemSpacing().X;
    const float Scale = LUILibrary::Scaled(1.0f);
    const bool bTree = Room >= (LeastTree + LeastList + LeastDetails) * Scale + Gap * 2.0f;
    const bool bBeside = Room >= (LeastList + LeastDetails) * Scale + Gap;
    if (!bBeside)
    {
        const float Half = LMathLibrary::Floor((Height - LUILibrary::GetItemSpacing().Y) * 0.45f);
        DrawList(Data, Translations, File, FVector2(Room, Half), false);
        WTextDetailsWidget::Draw(Data, Translations, Fits, Editor, FVector2(Room, Height - Half - LUILibrary::GetItemSpacing().Y));
        return;
    }
    float Tree = 0.0f;
    float Details = LMathLibrary::Clamp(Data.DetailsWidth * Scale, LeastDetails * Scale, Room - LeastList * Scale - Gap);
    if (bTree)
    {
        const float MostTree = Room - (LeastList + LeastDetails) * Scale - Gap * 2.0f;
        Tree = LMathLibrary::Clamp(Data.TreeWidth * Scale, LeastTree * Scale, MostTree);
        Details = LMathLibrary::Min(Details, Room - Tree - LeastList * Scale - Gap * 2.0f);
        DrawTree(Data, File, FVector2(Tree, Height));
        LUILibrary::SameLine(0.0f);
        (void)LUILibrary::Splitter("Localization.Tree", Tree, LeastTree * Scale, MostTree, Height);
        Data.TreeWidth = Tree / Scale;
        LUILibrary::SameLine(0.0f);
        Tree += Gap;
    }
    DrawList(Data, Translations, File, FVector2(Room - Tree - Details - Gap, Height), bTree);
    LUILibrary::SameLine(0.0f);
    float Wanted = Details;
    (void)LUILibrary::Splitter("Localization.Details", Wanted, LeastDetails * Scale, Room - Tree - LeastList * Scale - Gap, Height, true);
    if (Wanted != Details)
    {
        Data.DetailsWidth = Wanted / Scale;
    }
    LUILibrary::SameLine(0.0f);
    WTextDetailsWidget::Draw(Data, Translations, Fits, Editor, FVector2(Details, Height));
}

void WTextBrowserWidget::DrawTree(FLocalizationPanelData& Data, const FTranslationFile& File, FVector2 Size)
{
    static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Category")};
    LUILibrary::BeginRegion("Localization.Tree", Size);
    if (!LUILibrary::BeginTable("Localization.Tree", Columns, 0.0f, false))
    {
        LUILibrary::EndRegion();
        return;
    }
    const bool bUnused = Data.Query.Filter == ETextFilter::Unused;
    const TArray<FTextCoverage>& Coverage = File.Status.Coverage;
    TOptional<FTextQuery> Query;
    FString FoldedIn;
    for (int32 Index = 0; Index < Coverage.Num(); ++Index)
    {
        const FTextCoverage& Each = Coverage[Index];
        if (!FoldedIn.IsEmpty() && FProjectTexts::IsCategoryInside(Each.Category, FoldedIn))
        {
            continue;
        }
        const bool bWhole = Each.Category.IsEmpty();
        const bool bInner = !bWhole && Index + 1 < Coverage.Num() && FProjectTexts::IsCategoryInside(Coverage[Index + 1].Category, Each.Category);
        const bool bFolded = Data.Folded.Contains(Each.Category);
        FoldedIn = bInner && bFolded ? Each.Category : FString();
        const int32 Depth = bWhole ? 0 : Each.Category.Split(".").Num();
        const FString Name = bWhole ? FString("All texts") : Each.Category.Mid(Each.Category.FindLast(".") + 1);
        const MUIIdScope Scope(FString::Format("Category.{}", Each.Category));
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (bInner)
        {
            LUILibrary::Indent(static_cast<float>(Depth - 1) * LevelStep);
            if (LUILibrary::IconButton(bFolded ? EUIIcon::ChevronRight : EUIIcon::ChevronDown, bFolded ? "Expand" : "Collapse"))
            {
                if (bFolded)
                {
                    Data.Folded.Remove(Each.Category);
                }
                else
                {
                    Data.Folded.Add(Each.Category);
                }
            }
            LUILibrary::Unindent(static_cast<float>(Depth - 1) * LevelStep);
            LUILibrary::SameLine(0.0f);
        }
        if (DrawTreeRow("Row", Name, bInner ? 0 : Depth, bWhole, !bUnused && Data.Query.Category == Each.Category, LTextListsLibrary::CountLeft(Each)))
        {
            Query = MakeQuery(Data, Each.Category, false);
        }
        LUILibrary::Tooltip(FString::Format("{}\n{} of {} are translated, {} %.", bWhole ? Name : Each.Category, Each.Translated,
            FString::FormatCount(Each.Texts, "text", "texts"), Each.GetPercent()));
    }
    if (const int32 Unused = File.Status.Unused.Num() + File.Status.Unsure.Num(); Unused > 0)
    {
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        if (DrawTreeRow("Unused", "Not used", 1, false, bUnused, Unused))
        {
            Query = MakeQuery(Data, "", true);
        }
        LUILibrary::Tooltip("Not used\nTranslations of texts that the project does not have any more. They stay until you remove them.");
    }
    LUILibrary::EndTable();
    LUILibrary::EndRegion();
    if (Query.IsSet())
    {
        LLocalizationPanelLibrary::ShowTexts(Data, *Query);
    }
}

void WTextBrowserWidget::DrawCategoryMenu(FLocalizationPanelData& Data, const FTranslationFile& File)
{
    static constexpr FStringView All = "All texts";
    static constexpr FStringView Unused = "Not used";
    const bool bUnused = Data.Query.Filter == ETextFilter::Unused;
    const FStringView Picked = bUnused ? Unused : (Data.Query.Category.IsEmpty() ? All : FStringView(Data.Query.Category));
    if (LUILibrary::Button(FString::Format("{} {}###Category", Picked, LUILibrary::IconText(EUIIcon::ChevronDown)), EUIButton::Outline))
    {
        LUILibrary::OpenPopupMenu("Localization.Category");
    }
    LUILibrary::Tooltip("Category\nThe texts that the list shows.");
    if (!LUILibrary::BeginPopupMenu("Localization.Category"))
    {
        return;
    }
    TOptional<FTextQuery> Query;
    for (const FTextCoverage& Each : File.Status.Coverage)
    {
        const MUIIdScope Scope(FString::Format("Category.{}", Each.Category));
        const int32 Left = LTextListsLibrary::CountLeft(Each);
        const FStringView Name = Each.Category.IsEmpty() ? All : FStringView(Each.Category);
        if (LUILibrary::MenuItem(Name, Left > 0 ? FString::GroupDigits(Left) : FString(), !bUnused && Data.Query.Category == Each.Category))
        {
            Query = MakeQuery(Data, Each.Category, false);
        }
    }
    if (const int32 Count = File.Status.Unused.Num() + File.Status.Unsure.Num(); Count > 0)
    {
        LUILibrary::Separator();
        if (LUILibrary::MenuItem(Unused, FString::GroupDigits(Count), bUnused))
        {
            Query = MakeQuery(Data, "", true);
        }
    }
    LUILibrary::EndPopupMenu();
    if (Query.IsSet())
    {
        LLocalizationPanelLibrary::ShowTexts(Data, *Query);
    }
}

FTextQuery WTextBrowserWidget::MakeQuery(const FLocalizationPanelData& Data, FStringView Category, bool bUnused)
{
    FTextQuery Query = Data.Query;
    Query.Category = FString(Category);
    if (bUnused || Query.Filter == ETextFilter::Unused)
    {
        Query.Filter = bUnused ? ETextFilter::Unused : ETextFilter::All;
    }
    return Query;
}

bool WTextBrowserWidget::DrawTreeRow(FStringView Id, FStringView Name, int32 Depth, bool bStrong, bool bPicked, int32 Left)
{
    const bool bClicked = LUILibrary::SelectableRow(Id, bPicked);
    const FString Count = FString::GroupDigits(Left);
    const float CountWidth = Left > 0 ? LUILibrary::MeasureText(Count) : LUILibrary::GetLineHeight(EUIFont::Text);
    const float Indent = static_cast<float>(Depth) * LevelStep + (Depth > 0 ? 8.0f : 0.0f);
    LUILibrary::Indent(Indent);
    {
        const MUIFontScope Font(bStrong ? EUIFont::Strong : EUIFont::Text);
        LUILibrary::TextClipped(Name, LUILibrary::GetAvailableSize().X - CountWidth - LUILibrary::GetItemSpacing().X, bPicked || bStrong ? EUITone::Normal : EUITone::Muted);
    }
    LUILibrary::Unindent(Indent);
    LUILibrary::SameLine();
    LUILibrary::AlignRight(CountWidth);
    if (Left > 0)
    {
        LUILibrary::Text(Count, EUITone::Faint);
    }
    else
    {
        LUILibrary::Icon(EUIIcon::Check, EUITone::Ok);
    }
    return bClicked;
}

void WTextBrowserWidget::DrawList(FLocalizationPanelData& Data, MTranslations& Translations, const FTranslationFile& File, FVector2 Size, bool bTree)
{
    const FTextList& List = Data.List;
    LUILibrary::BeginRegion("Localization.List", Size);
    if (!bTree)
    {
        DrawCategoryMenu(Data, File);
    }
    const bool bRemove = List.Query.Filter == ETextFilter::Unused && DrawRemoveAll(List);
    if (List.Ids.IsEmpty())
    {
        LUILibrary::Space(8.0f);
        const bool bAll = Data.Query.Search.IsEmpty() && Data.Query.Filter == ETextFilter::All;
        LUILibrary::TextWrapped(bAll ? "This category has no texts." : "No text found. Change the search or the filter to see more.", EUITone::Faint);
        LUILibrary::EndRegion();
        return;
    }
    const bool bKeys = Size.X >= LUILibrary::Scaled(LeastForKeys);
    const FString SourceName = FString::Format("{}##Source", Translations.GetSourceName());
    const FString Name = FString::Format("{}##Translation", File.GetName());
    TArray<FUIColumn> Columns = {FUIColumn::Fixed("##State", 16.0f), FUIColumn::Stretched(SourceName), FUIColumn::Stretched(Name)};
    if (bKeys)
    {
        Columns.Add(FUIColumn::Fixed("Key or category", KeyWidth));
    }
    if (LUILibrary::BeginTable("Localization.Texts", Columns))
    {
        int32 First = 0;
        int32 Count = 0;
        WUILongListWidget::FindTableRows(List.Ids.Num(), Data.bReveal ? List.Ids.Find(Data.Picked) : IndexNone, First, Count);
        Data.bReveal = false;
        WUILongListWidget::LeaveTableRows(First);
        for (int32 Row = First; Row < First + Count; ++Row)
        {
            DrawRow(Data, Translations, File, List.Ids[Row], bKeys);
        }
        WUILongListWidget::LeaveTableRows(List.Ids.Num() - First - Count);
        LUILibrary::EndTable();
    }
    LUILibrary::EndRegion();
    if (bRemove)
    {
        LLocalizationPanelLibrary::Tell(Translations.RemoveUnused(Data.Query.Language, TArrayView<const FString>(List.Ids.GetData(), List.RemovableCount)));
    }
}

bool WTextBrowserWidget::DrawRemoveAll(const FTextList& List)
{
    const MUIDisabledScope Disabled(List.RemovableCount == 0);
    const FString Label = FString::Format("Remove {}##RemoveAll", FString::FormatCount(List.RemovableCount, "Translation", "Translations"));
    const bool bClicked = LUILibrary::Button(Label, EUIButton::Outline, EUIIcon::Trash);
    LUILibrary::Tooltip("Remove\nTakes the translations of this list that nothing uses out of the file. Ctrl Z brings them back.");
    return bClicked;
}

void WTextBrowserWidget::DrawRow(FLocalizationPanelData& Data, const MTranslations& Translations, const FTranslationFile& File, const FString& Id, bool bKeys)
{
    const int32* const Index = Translations.GetTexts().Indices.Find(Id);
    const FProjectText* const Text = Index != nullptr ? &Translations.GetTexts().Texts[*Index] : nullptr;
    const FLanguageText* const Entry = File.Find(Id);
    const FTextStatus* const Status = Index != nullptr && File.Status.Texts.IsValidIndex(*Index) ? &File.Status.Texts[*Index] : nullptr;
    const ETextState State = Status != nullptr ? Status->State : ETextState::Missing;
    const FString Source = Text != nullptr ? Text->Source : (Entry != nullptr ? Entry->Source : FString());
    LUILibrary::TableRow();
    LUILibrary::TableColumn();
    if (LUILibrary::SelectableRow(Id, Data.Picked == Id))
    {
        Data.Picked = Id;
    }
    if (LUILibrary::WasDoubleClicked())
    {
        Data.bFocusField = true;
    }
    if (State == ETextState::Changed || State == ETextState::Wrong)
    {
        // Not only a color tells what needs a look
        LUILibrary::Icon(State == ETextState::Wrong ? EUIIcon::CircleAlert : EUIIcon::TriangleAlert, GetStateTone(State));
    }
    else
    {
        LUILibrary::Dot(State == ETextState::Translated ? LUILibrary::GetStyle().Colors.Ok : LUILibrary::GetStyle().Colors.TextDim);
    }
    LUILibrary::Tooltip(Text != nullptr ? GetStateTooltip(State) : FStringView());
    LUILibrary::TableColumn();
    LUILibrary::TextClipped(Source.Replace("\n", " "), LUILibrary::GetAvailableSize().X);
    LUILibrary::TableColumn();
    if (Status != nullptr && !Status->Language.IsEmpty() && Status->Language != File.Language.Code)
    {
        // The words of a language around this one, such as those of pt in pt-BR
        LUILibrary::TextClipped(Status->Words.Replace("\n", " "), LUILibrary::GetAvailableSize().X, EUITone::Faint);
    }
    else if (Entry != nullptr && !Entry->Text.IsEmpty())
    {
        LUILibrary::TextClipped(Entry->Text.Replace("\n", " "), LUILibrary::GetAvailableSize().X);
    }
    else if (State == ETextState::Missing)
    {
        LUILibrary::Text("Missing", EUITone::Faint);
    }
    else
    {
        LUILibrary::Text("needs none", EUITone::Faint);
    }
    if (bKeys)
    {
        LUILibrary::TableColumn();
        const MUIFontScope Font(EUIFont::MonoSmall);
        LUILibrary::TextClipped(Text == nullptr ? Id : (Text->Key.IsEmpty() ? Text->Category : Text->Key), LUILibrary::GetAvailableSize().X, EUITone::Faint);
    }
}

FStringView WTextBrowserWidget::GetStateName(ETextState State)
{
    static constexpr FStringView Names[] = {"Translated", "Changed", "Wrong", "Missing"};
    return Names[static_cast<int32>(State)];
}

EUITone WTextBrowserWidget::GetStateTone(ETextState State)
{
    static constexpr EUITone Tones[] = {EUITone::Ok, EUITone::Warning, EUITone::Error, EUITone::Faint};
    return Tones[static_cast<int32>(State)];
}

FStringView WTextBrowserWidget::GetStateTooltip(ETextState State)
{
    static constexpr FStringView Tooltips[] = {
        "Translated\nPlayers see the translation, or the text needs none.",
        "Changed\nThe source text changed after the translation, so players see the source text until the translation is right for it.",
        "Wrong\nThe translation has a mistake, such as a placeholder that is not in it. Players see it as it is.",
        "Missing\nThere is no translation, so players see the source text.",
    };
    return Tooltips[static_cast<int32>(State)];
}
