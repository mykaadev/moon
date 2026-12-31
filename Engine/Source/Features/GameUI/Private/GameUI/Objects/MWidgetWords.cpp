#include "GameUI/Objects/MWidgetWords.h"

#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "GameUI/Types/FWidgetValues.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"

void MWidgetWords::Translate(const FWidgetTree& Tree, FStringView Path, const SLocalizationSubsystem& Localization)
{
    const FString NewCategory = LWidgetTreesLibrary::GetCategory(Tree, Path);
    if (Revision != Localization.GetRevision() || Category != NewCategory)
    {
        Revision = Localization.GetRevision();
        Category = NewCategory;
        Nodes.Clear();
    }
    Nodes.SetNum(Tree.Nodes.Num());
    for (int32 Index = 0; Index < Nodes.Num(); ++Index)
    {
        const FString* const Text = Tree.Nodes[Index].FindText();
        const FStringView Source = Text != nullptr ? FStringView(*Text) : FStringView();
        if (Nodes[Index].Source != Source)
        {
            Nodes[Index].Source = FString(Source);
            Nodes[Index].Translation = Localization.Translate(FText::FromSource(Source, Category));
        }
    }
}

void MWidgetWords::TakeSource(const FWidgetTree& Tree, const SLocalizationSubsystem& Localization)
{
    // These are no translations, so the next Translate makes all of them
    Revision = 0;
    Nodes.Clear();
    for (const FWidgetNode& Node : Tree.Nodes)
    {
        FTranslation& Translation = Nodes.Emplace().Translation;
        const FString* const Text = Node.FindText();
        Translation.Words = Text != nullptr ? *Text : FString();
        Translation.Language = Localization.GetSourceLanguage();
    }
}

FString MWidgetWords::Fill(int32 Index, const FWidgetValues& Values) const
{
    return Values.Fill(Nodes[Index].Translation.Words, Nodes[Index].Translation.Language);
}
