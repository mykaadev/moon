#include "LocalizationEditor/TextFits/Objects/MTextFits.h"

#include "Assets/Registries/MAssetRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Strings/Libraries/LTextFormatLibrary.h"
#include "GameUI/Libraries/LWidgetFileLibrary.h"
#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Registries/MWidgetTypeRegistry.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "LocalizationEditor/TextFits/Libraries/LTextFitsLibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Widgets/WUICanvasWidget.h"

MTextFits::MTextFits(const MAssetRegistry& InAssets, const MWidgetTypeRegistry& InTypes, MUIContext& InUI)
    : Assets(InAssets)
    , Types(InTypes)
    , UI(InUI)
{
}

TArray<FTextFit> MTextFits::Check(const FProjectText& Text, const FString& Words)
{
    Refresh();
    TArray<FTextFit> Fits;
    if (Words.IsEmpty())
    {
        return Fits;
    }
    const TArray<FString> Samples = LTextFitsLibrary::GetSamples(Words);
    const bool bValues = !LTextFormatLibrary::GetPlaceholders(Words).IsEmpty();
    TArray<FNamedFont> Fonts;
    for (const FTextPlace& Place : Text.Places)
    {
        const FAssetEntry* const Entry = Assets.FindAsset(Place.Asset);
        if (Entry == nullptr || Entry->Type != FGameUIAssetTypes::Widget)
        {
            // Nobody knows which widget shows it, so every font of the game counts
            for (const FNamedFont& Font : GetGameFonts())
            {
                AddFont(Fonts, Font);
            }
            continue;
        }
        const FWidgetScreenLook& Screen = FindScreen(Place.Asset);
        for (int32 Index = 0; Index < Screen.Tree.Nodes.Num(); ++Index)
        {
            const FWidgetNode& Node = Screen.Tree.Nodes[Index];
            const bool bShows = (Node.Type == EWidgetType::Text || Node.Type == EWidgetType::Button) && Node.Name == Place.Name && Node.Text == Text.Source;
            if (!bShows)
            {
                continue;
            }
            const FWidgetStyle& Style = LWidgetLayoutLibrary::FindStyle(Screen.Styles, Node.Style);
            AddFont(Fonts, FindFont(Style));
            if (const TOptional<float> Width = LTextFitsLibrary::GetWidth(Screen.Tree, Index); Width.IsSet())
            {
                Fits.Add(Measure(Style, *Width, Samples, bValues, LPathLibrary::GetBaseFileName(Entry->File)));
            }
        }
    }
    CheckLetters(Fonts, Samples, Fits);
    return Fits;
}

void MTextFits::Refresh()
{
    const uint64 Changes = Assets.GetChangeCount();
    if (SeenChanges != Changes)
    {
        SeenChanges = Changes;
        Screens.Clear();
        GameFonts.Clear();
    }
}

const FWidgetScreenLook& MTextFits::FindScreen(FAssetId Id)
{
    if (const FWidgetScreenLook* const Known = Screens.Find(Id))
    {
        return *Known;
    }
    const TResult<FString> Data = Assets.LoadText(Id, FGameUIAssetTypes::Widget);
    TResult<FWidgetTree> Tree = Data.IsOk() ? LWidgetFileLibrary::ParseTree(*Data, Id.ToString(), Types)
                                            : TResult<FWidgetTree>(Data.GetError());
    FWidgetScreenLook Screen;
    if (Tree.IsOk())
    {
        Screen.Tree = Tree.StealValue();
        Screen.Styles = ReadStyles(Screen.Tree.Styles);
    }
    return Screens.Add(Id, MoveTemp(Screen));
}

FWidgetStyleSet MTextFits::ReadStyles(FAssetId Id) const
{
    if (!Id.IsValid())
    {
        return {};
    }
    const TResult<FString> Data = Assets.LoadText(Id, FGameUIAssetTypes::Style);
    TResult<FWidgetStyleSet> Styles = Data.IsOk() ? LWidgetFileLibrary::ParseStyles(*Data, Id.ToString()) : TResult<FWidgetStyleSet>(Data.GetError());
    return Styles.IsOk() ? Styles.StealValue() : FWidgetStyleSet();
}

const TArray<MTextFits::FNamedFont>& MTextFits::GetGameFonts()
{
    if (!GameFonts.IsEmpty())
    {
        return GameFonts;
    }
    for (const FAssetEntry& Entry : Assets.GetEntries(FGameUIAssetTypes::Style))
    {
        for (const FWidgetStyle& Style : ReadStyles(Entry.Id).Styles)
        {
            AddFont(GameFonts, FindFont(Style));
        }
    }
    if (GameFonts.IsEmpty())
    {
        GameFonts.Add(FindFont(FWidgetStyle()));
    }
    return GameFonts;
}

MTextFits::FNamedFont MTextFits::FindFont(const FWidgetStyle& Style) const
{
    FNamedFont Found;
    if (const FAssetEntry* const Entry = Style.Font.IsValid() ? Assets.FindAsset(Style.Font) : nullptr)
    {
        Found.Name = LPathLibrary::GetBaseFileName(Entry->File);
        Found.Font = UI.FindOrAddFont(Style.Font.ToString(), [this, &Style]()
        {
            return Assets.LoadData(Style.Font, FGameUIAssetTypes::Font);
        });
    }
    if (!Found.Font.IsValid())
    {
        Found.Name = "the engine's font";
        Found.Font = UI.GetToolFont(EUIFont::Text);
    }
    return Found;
}

void MTextFits::AddFont(TArray<FNamedFont>& Fonts, const FNamedFont& Font)
{
    const bool bKnown = Fonts.ContainsByPredicate([&Font](const FNamedFont& Each)
    {
        return Each.Font.Font == Font.Font.Font;
    });
    if (!bKnown)
    {
        Fonts.Add(Font);
    }
}

FTextFit MTextFits::Measure(const FWidgetStyle& Style, float Width, const TArray<FString>& Samples, bool bValues, FStringView Screen) const
{
    const FNamedFont Font = FindFont(Style);
    float Widest = 0.0f;
    for (const FString& Sample : Samples)
    {
        Widest = LMathLibrary::Max(Widest, WUICanvasWidget::MeasureText(Font.Font, Style.FontSize, Sample).X);
    }
    FTextFit Fit;
    Fit.Title = FString::Format("Width in {}", Screen);
    Fit.Detail = FString::Format("{:.0f} of {:.0f}{}", LMathLibrary::Ceil(Widest), Width, bValues ? " without values" : "");
    Fit.bGood = Widest <= Width;
    Fit.Tooltip = FString::Format("{}\n{}{}", Fit.Title,
        Fit.bGood ? "The words fit in the widget." : "The words are wider than the widget. Shorten them, or make the widget wider.",
        bValues ? " What the game puts in for a placeholder comes on top." : "");
    return Fit;
}

void MTextFits::CheckLetters(const TArray<FNamedFont>& Fonts, const TArray<FString>& Samples, TArray<FTextFit>& OutFits)
{
    const FString Letters = FString::Join(Samples, "");
    const int32 Before = OutFits.Num();
    for (const FNamedFont& Font : Fonts)
    {
        const FString Missing = WUICanvasWidget::FindMissingLetters(Font.Font, Letters);
        if (Missing.IsEmpty())
        {
            continue;
        }
        FTextFit Fit;
        Fit.Title = FString::Format("Letters in {}", Font.Name);
        Fit.Detail = FString::Format("no {}", Missing);
        Fit.Tooltip = FString::Format("{}\nPlayers see a box in place of {}. Use a font that has these letters in the style of the widget.", Fit.Title, Missing);
        Fit.bGood = false;
        OutFits.Add(MoveTemp(Fit));
    }
    if (OutFits.Num() == Before && !Fonts.IsEmpty())
    {
        FTextFit Fit;
        Fit.Title = Fonts.Num() == 1 ? "Letters in the font" : "Letters in the fonts";
        Fit.Detail = "all there";
        Fit.Tooltip = FString::Format("{}\nEach letter is there, so nothing shows as a box.", Fit.Title);
        OutFits.Add(MoveTemp(Fit));
    }
}
