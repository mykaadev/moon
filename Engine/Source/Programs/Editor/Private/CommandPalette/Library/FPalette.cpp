#include "CommandPalette/Library/FPalette.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "CommandPalette/Library/FPaletteSearch.h"
#include "Commands/Library/FWorldCommands.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FEditorUserFiles.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "SceneEditing/MSceneDocument.h"
#include "Settings/MSettings.h"

static constexpr FLogCategory LogPalette = FLogCategory("Palette");

void FPalette::RequestOpen(FPaletteData& Data, FStringView Query)
{
    Data.bOpenNext = true;
    SetQuery(Data, Query);
}

bool FPalette::TakeOpenRequest(FPaletteData& Data)
{
    if (!Data.bOpenNext)
    {
        return false;
    }
    Data.bOpenNext = false;
    Data.bFocusSearch = true;
    return true;
}

bool FPalette::TakeFocus(FPaletteData& Data)
{
    const bool bFocus = Data.bFocusSearch;
    Data.bFocusSearch = false;
    return bFocus;
}

void FPalette::SetQuery(FPaletteData& Data, FStringView Text)
{
    Data.Query = FString(Text);
    Data.bStale = true;
    Data.Chosen = 0;
}

FString FPalette::GetScope(const FPaletteData& Data, MEditor& Editor)
{
    const FStringView Sign = FPaletteSearch::GetSign(Data.Query);
    if (Sign == "@")
    {
        const FAssetEntry* const Entry = Editor.FindDocumentAsset(Editor.GetActiveFile());
        return Entry != nullptr ? FString::Format("Entities in {}", MAssetRegistry::GetDisplayName(*Entry)) : FString("Entities");
    }
    return FString(Sign == ">" ? FStringView("Commands") : Sign == "/" ? FStringView("Assets") : FStringView());
}

const TArray<FPaletteItem>& FPalette::GetItems(FPaletteData& Data, MEditor& Editor)
{
    if (Data.bStale)
    {
        ReadRecent(Data, Editor);
        Data.Items = FPaletteSearch(Data, Editor).Find();
        Data.bStale = false;
    }
    Data.Chosen = FMath::Clamp(Data.Chosen, 0, FMath::Max(Data.Items.Num() - 1, 0));
    return Data.Items;
}

bool FPalette::TakeMoved(FPaletteData& Data)
{
    const bool bMoved = Data.bMoved;
    Data.bMoved = false;
    return bMoved;
}

TOptional<FString> FPalette::OnKey(FPaletteData& Data, MEditor& Editor, EUIFieldKey Key)
{
    const TArray<FPaletteItem>& Items = GetItems(Data, Editor);
    if (Key == EUIFieldKey::Up && Data.Query.IsEmpty() && Data.Chosen == 0 && !Data.Lines.IsEmpty())
    {
        return Data.Lines[0];
    }
    if (Key != EUIFieldKey::Tab)
    {
        Data.Chosen = FMath::Clamp(Data.Chosen + (Key == EUIFieldKey::Down ? 1 : -1), 0, FMath::Max(Items.Num() - 1, 0));
        Data.bMoved = true;
        return {};
    }

    // Tab writes the chosen command or suggestion as a line
    if (Items.IsEmpty() || (Items[Data.Chosen].Kind != EPaletteKind::Command && Items[Data.Chosen].Kind != EPaletteKind::Text))
    {
        return {};
    }
    return Items[Data.Chosen].Kind == EPaletteKind::Text ? Items[Data.Chosen].Id : FString::Format("{} ", Items[Data.Chosen].Id);
}

bool FPalette::GoBack(FPaletteData& Data)
{
    if (Data.Query.IsEmpty())
    {
        return true;
    }
    SetQuery(Data, {});
    Data.bFocusSearch = true;
    return false;
}

FString FPalette::GetLineToFill(const FCommandDesc& Command)
{
    for (const FCommandInput& Input : Command.Inputs)
    {
        if (Input.bRequired)
        {
            return FString::Format("{} --{}=", Command.Id, Input.Name);
        }
    }
    return FString();
}

bool FPalette::Run(FPaletteData& Data, MEditor& Editor, TResult<FString>& OutMessage)
{
    const TArray<FPaletteItem>& Items = GetItems(Data, Editor);
    if (Items.IsEmpty())
    {
        Data.bFocusSearch = true;
        return false;
    }
    const FPaletteItem Item = Items[Data.Chosen];

    // A command without its values waits for them; a line is only its id then
    const FCommandDesc* const Command = Item.Kind == EPaletteKind::Command || Item.Kind == EPaletteKind::Line
        ? Editor.GetCommands().FindCommand(Item.Id)
        : nullptr;
    const FString Line = Item.Kind == EPaletteKind::Text ? Item.Id : Command != nullptr ? GetLineToFill(*Command) : FString();
    if (!Line.IsEmpty() && Item.Reason.IsEmpty())
    {
        SetQuery(Data, Line);
        Data.bFocusSearch = true;
        return false;
    }
    if (!Item.Reason.IsEmpty())
    {
        OutMessage = MakeError("{}: {}", Item.Name, Item.Reason);
        return true;
    }
    switch (Item.Kind)
    {
    case EPaletteKind::Asset:
        OutMessage = RunCommand(Editor, "asset.open", MCommandArguments().SetArgument("asset", Item.Id));
        break;
    case EPaletteKind::Command:
        PutFirst(Data.Ran, Item.Id, 6);
        OutMessage = RunCommand(Editor, Item.Id, {});
        break;
    case EPaletteKind::Setting:
        OutMessage = RunCommand(Editor, "settings.open", MCommandArguments().SetArgument("search", Item.Id));
        break;
    case EPaletteKind::Section:
        OutMessage = RunCommand(Editor, "settings.open", MCommandArguments().SetArgument("section", Item.Id));
        break;
    case EPaletteKind::Panel:
        OutMessage = RunCommand(Editor, "panel.show", MCommandArguments().SetArgument("panel", Item.Id));
        break;
    case EPaletteKind::Entity:
        OutMessage = ShowEntity(Editor, Item.Id);
        break;
    case EPaletteKind::Line:
        OutMessage = RunLine(Data, Editor, Item.Id);
        break;
    case EPaletteKind::Text:
        break;
    }
    return true;
}

TResult<FString> FPalette::RunCommand(MEditor& Editor, FStringView Id, const MCommandArguments& Arguments)
{
    const TResult<FCommandResult> Result = Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
    ENGINE_RETURN_IF_ERROR(Result);
    return Result->Message;
}

TResult<FString> FPalette::RunLine(FPaletteData& Data, MEditor& Editor, const FString& Line)
{
    PutFirst(Data.Lines, Line, 10);
    if (Editor.GetCommands().FindCommand(Line.Split(" ", true)[0]) != nullptr)
    {
        const TResult<FCommandResult> Result = Editor.GetCommands().RunLine(Line, EChangeSource::Editor);
        ENGINE_RETURN_IF_ERROR(Result);
        return Result->Message;
    }

    // The console answers with lines; the last one says how it went
    MConsole& Console = Editor.GetApplication().GetConsole();
    Console.Execute(Line);
    if (Console.GetLines().IsEmpty())
    {
        return FString();
    }
    const FConsoleLine& Answer = Console.GetLines().Last();
    if (Answer.Tone == EConsoleTone::Error)
    {
        return MakeError("{}", Answer.Text);
    }
    return Answer.Tone == EConsoleTone::Input ? FString() : Answer.Text;
}

TResult<FString> FPalette::ShowEntity(MEditor& Editor, FStringView Reference)
{
    const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Reference);
    ENGINE_RETURN_IF_ERROR(Entity);
    Editor.Select(*Entity);
    return Entity->HasComponent<FTransformComponent>() ? RunCommand(Editor, "view.focus", {}) : TResult<FString>(FString());
}

bool FPalette::Browse(FPaletteData& Data, MEditor& Editor)
{
    const TArray<FPaletteItem>& Items = GetItems(Data, Editor);
    if (Items.IsEmpty())
    {
        return false;
    }
    const FPaletteItem& Item = Items[Data.Chosen];
    FString Asset = Item.Kind == EPaletteKind::Asset ? Item.Id : FString();
    if (Item.Kind == EPaletteKind::Entity)
    {
        const TResult<MEntity> Entity = FWorldCommands::FindEntity(Editor.GetShownWorld(), Item.Id);
        const TResult<FAssetId> Found = Entity.IsOk() ? FAssetPlacement::FindAssetOf(*Entity) : TResult<FAssetId>(FAssetId());
        Asset = Found.IsOk() && Found->IsValid() ? Found->ToString() : FString();
    }
    return !Asset.IsEmpty() && RunCommand(Editor, "content.browse", MCommandArguments().SetArgument("asset", Asset)).IsOk();
}

void FPalette::PutFirst(TArray<FString>& List, const FString& Text, int32 Most)
{
    List.Remove(Text);
    List.Insert(Text, 0);
    if (List.Num() > Most)
    {
        List.SetNum(Most);
    }
}

void FPalette::NoteOpened(FPaletteData& Data, MEditor& Editor, FAssetId Id)
{
    ReadRecent(Data, Editor);
    Data.Recent.Remove(Id);
    Data.Recent.Insert(Id, 0);
    if (Data.Recent.Num() > MaxRecent)
    {
        Data.Recent.SetNum(MaxRecent);
    }
    if (Editor.GetApplication().GetSubsystem<MSettings>().GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    FString Text;
    for (const FAssetId Each : Data.Recent)
    {
        Text.Append(FString::Format("{}\n", Each));
    }
    if (const TResult<void> Saved = FEditorUserFiles::Save(RecentFolder, Editor.GetProjectName(), Text); Saved.IsError())
    {
        FLog::Warning(LogPalette, "The recent assets are not kept: {}", Saved.GetError().Message);
    }
}

void FPalette::ReadRecent(FPaletteData& Data, MEditor& Editor)
{
    if (Data.bRecentRead)
    {
        return;
    }
    Data.bRecentRead = true;
    if (Editor.GetApplication().GetSubsystem<MSettings>().GetFile(ESettingLayer::User).IsEmpty())
    {
        return;
    }
    const TResult<TOptional<FString>> Text = FEditorUserFiles::Load(RecentFolder, Editor.GetProjectName());
    if (Text.IsError() || !Text->IsSet())
    {
        return;
    }
    for (const FString& Line : Text->GetValue().Split("\n", true))
    {
        if (const TOptional<FAssetId> Id = FAssetId::Parse(Line.View().TrimStartAndEnd()); Id.IsSet() && Data.Recent.Num() < MaxRecent)
        {
            Data.Recent.Add(Id.GetValue());
        }
    }
}
