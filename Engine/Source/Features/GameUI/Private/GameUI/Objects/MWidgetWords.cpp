#include "GameUI/Objects/MWidgetWords.h"

#include "GameUI/Libraries/LWidgetLayoutLibrary.h"
#include "GameUI/Libraries/LWidgetTreesLibrary.h"
#include "Localization/Subsystems/SLocalizationSubsystem.h"

void MWidgetWords::Translate(const FWidgetTree& Tree, FStringView Path, const SLocalizationSubsystem& Localization)
{
    const FString NewCategory = LWidgetTreesLibrary::GetCategory(Tree, Path);
    if (Revision != Localization.GetRevision() || Category != NewCategory)
    {
        Revision = Localization.GetRevision();
        Category = NewCategory;
        Nodes.Clear();
        Bound.Clear();
    }
    Nodes.SetNum(Tree.Nodes.Num());
    for (int32 Index = 0; Index < Nodes.Num(); ++Index)
    {
        const FString& Source = Tree.Nodes[Index].Text;
        if (Nodes[Index].Source != Source)
        {
            Nodes[Index].Source = Source;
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
        Translation.Words = Node.Text;
        Translation.Language = Localization.GetSourceLanguage();
    }
}

void MWidgetWords::AddLocalizedTexts(FWidgetBindings& Bindings, const SLocalizationSubsystem& Localization)
{
    for (const auto& [Name, Text] : Bindings.LocalizedTexts)
    {
        FBoundWords& Words = Bound.FindOrAdd(Name);
        if (Words.Text != Text)
        {
            Words.Text = Text;
            Words.Words = Localization.GetText(Text);
        }
        Bindings.Texts.Add(Name, Words.Words);
    }
}

void MWidgetWords::Fill(const FWidgetBindings& Bindings)
{
    for (FNodeWords& Node : Nodes)
    {
        Node.Shown = LWidgetLayoutLibrary::ResolveText(Node.Translation.Words, Node.Translation.Language, Bindings);
    }
}
