#include "CommandPalette/Library/FPaletteSearch.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FEntityIcons.h"
#include "Components/Data/Components.h"
#include "Documents/MEditorDocument.h"
#include "MEditor.h"
#include "ProjectSettingsPanel/Library/FProjectSettingsSteps.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"
#include "UI/Library/FUIStyles.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

FPaletteSearch::FPaletteSearch(const FPaletteData& InData, MEditor& InEditor)
    : Data(InData)
    , Editor(InEditor)
    , Sign(GetSign(InData.Query))
    , Text(FString(InData.Query.View().RightChop(Sign.Len()).TrimStartAndEnd()).ToLower())
    , Words(Text.Split(" ", true))
{
}

FStringView FPaletteSearch::GetSign(FStringView Query)
{
    const FStringView First = Query.Left(1);
    return First == ">" || First == "/" || First == "@" ? First : FStringView();
}

TArray<FPaletteItem> FPaletteSearch::Find()
{
    if (Words.IsEmpty() && Sign.IsEmpty())
    {
        AddOpenAndRecent();
        return MoveTemp(Items);
    }
    const bool bAll = Sign.IsEmpty();
    if (bAll || Sign == "/")
    {
        AddAssets();
    }
    if (bAll || Sign == ">")
    {
        AddCommands();
    }
    if (bAll)
    {
        AddSettings();
        AddPanels();
    }
    if (bAll || Sign == "@")
    {
        AddEntities();
    }
    Items.StableSort([](const FPaletteItem& Left, const FPaletteItem& Right)
    {
        return Left.Rank < Right.Rank;
    });
    if (Items.Num() > MaxItems)
    {
        Items.SetNum(MaxItems);
    }
    if (bAll || Sign == ">")
    {
        AddLines();
    }
    return MoveTemp(Items);
}

bool FPaletteSearch::Matches(FStringView Name, int32& OutRank, TArray<int32>& OutLit) const
{
    OutRank = 0;
    if (Words.IsEmpty())
    {
        return true;
    }
    const auto StartsWord = [Name](int32 Index)
    {
        const char Before = Index > 0 ? Name[Index - 1] : ' ';
        return !FChar::IsAlphaNumeric(Before)
            || ((FChar::IsUpper(Name[Index]) || FChar::IsDigit(Name[Index])) && FChar::IsLower(Before));
    };
    const auto Light = [&OutLit](int32 Start, int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            OutLit.Add(Start + Index);
        }
    };

    // The start of a word is best
    int32 Anywhere = IndexNone;
    for (int32 At = Name.Find(Text, ECaseSensitivity::Insensitive); At != IndexNone; At = Name.Find(Text, ECaseSensitivity::Insensitive, At + 1))
    {
        if (StartsWord(At))
        {
            Light(At, Text.Len());
            return true;
        }
        Anywhere = Anywhere == IndexNone ? At : Anywhere;
    }

    // Then the first letters of words, such as "ob" for Output Browser
    if (Text.Len() > 1)
    {
        int32 Found = 0;
        for (int32 Index = 0; Index < Name.Len() && Found < Text.Len(); ++Index)
        {
            if (StartsWord(Index) && FChar::ToLower(Name[Index]) == Text[Found])
            {
                OutLit.Add(Index);
                ++Found;
            }
        }
        if (Found == Text.Len())
        {
            OutRank = 10;
            return true;
        }
        OutLit.Clear();
    }

    // Then the text anywhere, then each word anywhere
    if (Anywhere != IndexNone)
    {
        Light(Anywhere, Text.Len());
        OutRank = 20;
        return true;
    }
    for (const FString& Word : Words)
    {
        const int32 At = Name.Find(Word, ECaseSensitivity::Insensitive);
        if (At == IndexNone)
        {
            OutLit.Clear();
            return false;
        }
        Light(At, Word.Len());
    }
    OutRank = 30;
    return true;
}

void FPaletteSearch::Add(FPaletteItem Item, int32 Bonus, bool bAlso)
{
    int32 Rank = 0;
    if (!Matches(Item.Name, Rank, Item.Lit))
    {
        if (!bAlso)
        {
            return;
        }
        Rank = 40;
    }
    Item.Rank = Rank + Bonus + (Item.Reason.IsEmpty() ? 0 : 100);
    Items.Add(MoveTemp(Item));
}

void FPaletteSearch::AddOpenAndRecent()
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    TArray<FAssetId> Open;
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        const FAssetEntry* const Entry = Editor.FindDocumentAsset(Document->GetFile());
        if (Entry == nullptr)
        {
            continue;
        }
        FPaletteItem Item = DescribeAsset(*Entry);
        Item.Head = FString(Open.IsEmpty() ? FStringView("Open") : FStringView());
        Items.Add(MoveTemp(Item));
        Open.Add(Entry->Id);
    }
    bool bFirst = true;
    for (const FAssetId Id : Data.Recent)
    {
        const FAssetEntry* const Entry = Assets.FindAsset(Id);
        if (Entry == nullptr || Open.Contains(Id))
        {
            continue;
        }
        FPaletteItem Item = DescribeAsset(*Entry);
        Item.Head = FString(bFirst ? FStringView("Recent") : FStringView());
        bFirst = false;
        Items.Add(MoveTemp(Item));
    }
}

FPaletteItem FPaletteSearch::DescribeAsset(const FAssetEntry& Entry) const
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry.Type);
    FPaletteItem Item;
    Item.Kind = EPaletteKind::Asset;
    Item.Id = Entry.Id.ToString();
    Item.Name = MAssetRegistry::GetDisplayName(Entry);
    Item.Context = Assets.GetLabel(Entry.Type);
    Item.Tip = Assets.GetDisplayPath(Entry);
    Item.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    Item.IconColor = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : SUI::GetStyle().Colors.EntityOther;
    for (const MEditorDocument* const Document : Editor.GetDocuments())
    {
        const FAssetEntry* const Shown = Editor.FindDocumentAsset(Document->GetFile());
        Item.bUnsaved = Item.bUnsaved || (Shown != nullptr && Shown->Id == Entry.Id && Document->GetFile().GetUnsavedCount() > 0);
    }
    return Item;
}

void FPaletteSearch::AddAssets()
{
    for (const FAssetEntry& Entry : Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetEntries())
    {
        // Only a match is worth its text
        int32 Rank = 0;
        TArray<int32> Lit;
        if (Matches(MAssetRegistry::GetDisplayName(Entry), Rank, Lit))
        {
            Add(DescribeAsset(Entry), Data.Recent.Contains(Entry.Id) ? -2 : 0);
        }
    }
}

void FPaletteSearch::AddCommands()
{
    const FColor Color = SUI::GetStyle().Colors.TextMuted;
    for (const FCommandDesc& Command : Editor.GetCommands().GetCommands())
    {
        FPaletteItem Item;
        Item.Kind = EPaletteKind::Command;
        Item.Id = Command.Id;
        Item.Name = Command.Title;
        Item.Context = Command.Category;
        Item.Key = Command.Shortcut;
        Item.Tip = Command.Description;
        Item.Icon = EUIIcon::Terminal;
        Item.IconColor = Color;
        if (!Editor.GetCommands().CanRun(Command.Id))
        {
            Item.Reason = FString(Editor.IsPlaying() && Command.bUndoable ? FStringView("Not while the game plays: Stop first.")
                                                                          : FStringView("Not available now."));
        }
        const bool bById = !Text.IsEmpty() && Command.Id.Contains(Text, ECaseSensitivity::Insensitive);
        Add(MoveTemp(Item), Data.Ran.Contains(Command.Id) ? -2 : 0, bById);
    }
}

void FPaletteSearch::AddSettings()
{
    const FColor Color = SUI::GetStyle().Colors.TextMuted;
    for (const FSettingsSectionView& Section : FProjectSettings::GetSections(FProjectSettingsData(), Editor))
    {
        FPaletteItem Item;
        Item.Kind = EPaletteKind::Section;
        Item.Id = Section.Name;
        Item.Name = Section.Name;
        Item.Context = FString::Format("Settings \xE2\x80\xBA {}", Section.Group);
        Item.Icon = EUIIcon::Settings;
        Item.IconColor = Color;
        Add(MoveTemp(Item));
    }
    for (const FSettingInfo& Info : Editor.GetApplication().GetSubsystem<MSettings>().GetSettings())
    {
        // The keys of commands have rows of their own in Keyboard Shortcuts
        const FString Section = FProjectSettingsSteps::GetSectionOf(Info);
        if (Section == MEditor::ShortcutsSection)
        {
            continue;
        }
        FPaletteItem Item;
        Item.Kind = EPaletteKind::Setting;
        Item.Id = Info.Name;
        Item.Name = FProjectSettingsSteps::GetDisplayName(Info.Name);
        Item.Context = FString::Format("Settings \xE2\x80\xBA {}", Section);
        Item.Tip = FString::Format("{}\n{}", Info.Name, Info.Description);
        Item.Icon = EUIIcon::Settings;
        Item.IconColor = Color;
        Add(MoveTemp(Item));
    }
}

void FPaletteSearch::AddPanels()
{
    const FColor Color = SUI::GetStyle().Colors.TextMuted;
    for (const FUIPanel& Panel : Editor.GetApplication().GetUI().GetPanels().GetPanels())
    {
        if (!Panel.Desc.bListed)
        {
            continue;
        }
        FPaletteItem Item;
        Item.Kind = EPaletteKind::Panel;
        Item.Id = FString(Panel.Desc.Id.GetText());
        Item.Name = Panel.Desc.Title;
        Item.Context = FString(Panel.Desc.bMainSection ? FStringView("Window") : FStringView("Window \xE2\x80\xBA Debug"));
        Item.Icon = Panel.Desc.Icon == EUIIcon::None ? EUIIcon::LayoutTemplate : Panel.Desc.Icon;
        Item.IconColor = Color;
        Add(MoveTemp(Item));
    }
}

void FPaletteSearch::AddEntities()
{
    Editor.GetShownWorld().Each<FNameComponent>([this](MEntity Entity, const FNameComponent& Name)
    {
        // Only a match is worth its text
        int32 Rank = 0;
        TArray<int32> Lit;
        if (Entity.HasComponent<FSceneSettingsComponent>() || Entity.HasComponent<FGeneratedComponent>() || !Matches(Name.Name, Rank, Lit))
        {
            return;
        }
        FPaletteItem Item;
        Item.Kind = EPaletteKind::Entity;
        Item.Id = FWorldCommands::GetReference(Entity);
        Item.Name = FString(Entity.GetName());
        Item.Context = FString(Entity.GetParent().IsValid() ? Entity.GetParent().GetName() : Entity.GetFolder());
        Item.Tip = FString(FEntityIcons::GetName(FEntityIcons::GetType(Entity)));
        Item.Icon = FEntityIcons::GetIcon(Entity);
        Item.IconColor = FEntityIcons::GetColor(Entity);
        Add(MoveTemp(Item));
    });
}

void FPaletteSearch::AddLines()
{
    if (Words.IsEmpty())
    {
        return;
    }
    const FString Typed(Data.Query.View().RightChop(Sign.Len()).TrimStartAndEnd());
    const FString First = Typed.Split(" ", true)[0];
    MConsole& Console = Editor.GetApplication().GetConsole();
    FPaletteItem Item;
    Item.Kind = EPaletteKind::Line;
    Item.Id = Typed;
    Item.Name = Typed;
    Item.Key = "Enter";
    Item.Icon = EUIIcon::Terminal;
    Item.IconColor = SUI::GetStyle().Colors.Accent;
    if (const FCommandDesc* const Command = Editor.GetCommands().FindCommand(First))
    {
        Item.Context = FString(MCommands::GetUsage(*Command).View().Mid(Command->Id.Len()).TrimStartAndEnd());
        Item.Tip = Command->Description;
        Items.Insert(MoveTemp(Item), 0);
        return;
    }

    // What the console knows: a setting, or one of its commands
    const bool bSetting = Editor.GetApplication().GetSubsystem<MSettings>().FindSetting(First).IsSet();
    const bool bCommand = Console.GetCommands().ContainsByPredicate([&Typed](const FConsoleCommandDesc* Command)
    {
        return Typed == Command->Name || Typed.StartsWith(FString::Format("{} ", Command->Name));
    });
    int32 Place = 0;
    if (bSetting || bCommand)
    {
        Item.Context = "Console";
        Items.Insert(MoveTemp(Item), Place++);
    }
    if (!Data.Query.Contains(" "))
    {
        return;
    }
    static constexpr int32 MaxSuggestions = 5;
    for (const FConsoleSuggestion& Suggestion : Console.GetSuggestions(Typed, MaxSuggestions))
    {
        FPaletteItem Next;
        Next.Kind = EPaletteKind::Text;
        Next.Id = Suggestion.Completion;
        Next.Name = Suggestion.Label;
        Next.Context = "Console";
        Next.Tip = Suggestion.Description;
        Next.Icon = EUIIcon::Terminal;
        Next.IconColor = SUI::GetStyle().Colors.TextMuted;
        Items.Insert(MoveTemp(Next), Place++);
    }
}
