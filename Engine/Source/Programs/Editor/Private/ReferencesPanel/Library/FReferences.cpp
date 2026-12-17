#include "ReferencesPanel/Library/FReferences.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommandArguments.h"
#include "Commands/MCommands.h"
#include "MEditor.h"
#include "Menus/Library/FMenus.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

// What stands between a scene and its object in the place of a link
static constexpr FStringView ObjectMark = " \xE2\x80\xBA ";

// The most names that a sentence lists
static constexpr int32 MaxNames = 5;

void FReferences::RegisterCommands(MEditorTool& Tool, FReferencesData& Data, MEditor& Editor)
{
    FCommandDesc Command("asset.references", "Show References");
    Command.Category = "Asset";
    Command.Description = "Shows what uses an asset and what it uses, as a graph. Without --asset, the one selected in the Content Browser.";
    Command.Inputs = {FCommandInput::MakeOptional(
        "asset", "asset", "The asset's name, its path in Content, or its id; left out, the selected one")};
    Command.Run = [&Data, &Editor](const MCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
        const FString* const Named = Arguments.FindArgument("asset");
        const TResult<FAssetEntry> Entry = Assets.Resolve(Named != nullptr ? *Named : Editor.GetBrowsedAsset().ToString());
        if (Entry.IsError())
        {
            return Named != nullptr ? Entry.GetError() : MakeError("Select an asset in the Content Browser, or give --asset.");
        }
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::References);
        Refresh(Data, Editor);
        Show(Data, Editor, Entry->Id);
        return FCommandResult(FString::Format("{} is used by {} and uses {}.", MAssetRegistry::GetDisplayName(*Entry),
            FindUserNames(Data, Editor).Num(), GetNames(Data, 1).Num()));
    };
    Tool.RegisterCommand(MoveTemp(Command));
}

void FReferences::Update(FReferencesData& Data, MEditor& Editor)
{
    if (Data.ScanCount != Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetScanCount())
    {
        Refresh(Data, Editor);
    }
}

void FReferences::Refresh(FReferencesData& Data, MEditor& Editor)
{
    Data.ScanCount = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetScanCount();
    Data.Links = FAssetCommands::FindLinks(Editor.GetAuthoringContext());
    if (!Data.Asset.IsValid())
    {
        Data.Asset = Editor.GetBrowsedAsset();
    }
    Build(Data, Editor);
}

void FReferences::Show(FReferencesData& Data, MEditor& Editor, FAssetId Asset)
{
    if (!Asset.IsValid() || Asset == Data.Asset)
    {
        return;
    }
    if (Data.Asset.IsValid())
    {
        Data.Back.Add(Data.Asset);
    }
    Data.Asset = Asset;
    Build(Data, Editor);
}

void FReferences::GoBack(FReferencesData& Data, MEditor& Editor)
{
    if (!Data.Back.IsEmpty())
    {
        Data.Asset = Data.Back.Last();
        Data.Back.RemoveAt(Data.Back.Num() - 1);
        Build(Data, Editor);
    }
}

void FReferences::Build(FReferencesData& Data, MEditor& Editor)
{
    Data.Nodes.Clear();
    Data.Edges.Clear();
    Data.MostRows = 1;
    if (!Data.Asset.IsValid())
    {
        return;
    }
    Data.Nodes.Add(MakeNode(Editor, Data.Asset, ""));
    for (int32 Level = 1; Level <= Data.Depth; ++Level)
    {
        if (Data.bUsers)
        {
            AddColumn(Data, Editor, -Level);
        }
        if (Data.bUses)
        {
            AddColumn(Data, Editor, Level);
        }
    }
    Data.DeleteText = DescribeDelete(Data, Editor);
    Data.Problem = DescribeProblem(Data, Editor);
}

void FReferences::AddColumn(FReferencesData& Data, MEditor& Editor, int32 Column)
{
    const bool bUsers = Column < 0;
    const int32 Inner = bUsers ? Column + 1 : Column - 1;
    const int32 Before = Data.Nodes.Num();
    int32 Rows = 0;
    for (int32 Near = 0; Near < Before; ++Near)
    {
        const FAssetId NearId = Data.Nodes[Near].Id;
        if (Data.Nodes[Near].Column != Inner || !NearId.IsValid())
        {
            continue;
        }
        for (const FAssetLink& Link : Data.Links.Links)
        {
            const FAssetId Id = bUsers ? Link.From.Holder : Link.Used;
            if ((bUsers ? Link.Used : Link.From.Holder) != NearId || Id == Data.Asset)
            {
                continue;
            }

            // An asset has one box in a column, however many links it has
            FReferenceNode Node = MakeNode(Editor, Id, Link.From.Where);
            int32 Index = IndexNone;
            for (int32 Other = Before; Other < Data.Nodes.Num(); ++Other)
            {
                if (Data.Nodes[Other].Id == Id && (Id.IsValid() || Data.Nodes[Other].Name == Node.Name))
                {
                    Index = Other;
                    break;
                }
            }
            if (Index == IndexNone)
            {
                Index = Data.Nodes.Num();
                Node.Column = Column;
                Node.Row = Rows++;
                Data.Nodes.Add(MoveTemp(Node));
            }
            const FString Field = FString::Format("\n{}", Link.From.Field);
            if (FString& Tooltip = Data.Nodes[Index].Tooltip; !Tooltip.Contains(Field))
            {
                Tooltip.Append(Field);
            }
            Data.Edges.AddUnique(bUsers ? FReferenceEdge(Index, Near) : FReferenceEdge(Near, Index));
        }
    }
    Data.MostRows = FMath::Max(Data.MostRows, Rows);
}

FReferenceNode FReferences::MakeNode(MEditor& Editor, FAssetId Id, FStringView Where)
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FReferenceNode Node;
    Node.Id = Id;
    if (const FAssetEntry* const Entry = Id.IsValid() ? Assets.FindAsset(Id) : nullptr)
    {
        const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry->Type);
        Node.Name = MAssetRegistry::GetDisplayName(*Entry);
        Node.Type = Assets.GetLabel(Entry->Type);
        Node.Tooltip = Assets.GetDisplayPath(*Entry);
        Node.Color = Type != nullptr ? FUIStyles::GetHueColor(SUI::GetStyle(), Type->Hue) : Colors.EntityOther;
        Node.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    }
    else if (Id.IsValid())
    {
        Node.bMissing = true;
        Node.Name = Id.ToString();
        Node.Type = "Missing";
        Node.Tooltip = "The asset was deleted, or its .meta file is gone";
        Node.Color = Colors.Error;
        Node.Icon = EUIIcon::TriangleAlert;
    }
    else
    {
        // The untitled scene names the object after a mark; the box is for all of it
        const int32 Mark = Where.Find(ObjectMark);
        Node.Name = FString(Mark == IndexNone ? Where : Where.Left(Mark));
        Node.Type = Mark == IndexNone ? "Project file" : "Not saved yet";
        Node.Tooltip = Node.Name;
        Node.Color = Colors.Text;
    }
    return Node;
}

TArray<FMenuItem> FReferences::BuildAssetMenu(const FReferencesData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        Items.Add(FMenus::Action(MAssetRegistry::GetDisplayName(Entry), EMenuItemType::Action, Entry.Id == Data.Asset, true,
            Entry.Id.ToString(), Assets.GetDisplayPath(Entry)));
    }
    return Items;
}

TArray<FString> FReferences::GetNames(const FReferencesData& Data, int32 Column)
{
    TArray<FString> Names;
    for (const FReferenceNode& Node : Data.Nodes)
    {
        if (Node.Column == Column)
        {
            Names.Add(Node.Name);
        }
    }
    return Names;
}

TArray<FString> FReferences::FindUserNames(const FReferencesData& Data, MEditor& Editor)
{
    TArray<FString> Names;
    for (const FAssetLink& Link : Data.Links.Links)
    {
        if (Link.Used == Data.Asset)
        {
            Names.AddUnique(MakeNode(Editor, Link.From.Holder, Link.From.Where).Name);
        }
    }
    return Names;
}

FString FReferences::DescribeDelete(const FReferencesData& Data, MEditor& Editor)
{
    TArray<FString> Names = FindUserNames(Data, Editor);
    if (Names.IsEmpty())
    {
        return Data.Links.Unread.IsEmpty() ? FString("Nothing uses it, so you can delete it.")
                                           : FString::Format("Nothing known uses it, but {} cannot be read.",
                                                 FString::FormatCount(Data.Links.Unread.Num(), "file", "files"));
    }
    const int32 More = Names.Num() - MaxNames;
    if (More > 0)
    {
        Names.SetNum(MaxNames);
        Names.Add(FString::Format("{} more", More));
    }
    return FString::Format("Breaks a link in {}.", FString::Join(Names, ", "));
}

FString FReferences::DescribeProblem(const FReferencesData& Data, MEditor& Editor)
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    if (Assets.FindAsset(Data.Asset) == nullptr)
    {
        return FString("This asset is gone, but these still point at it. Pick another asset there.");
    }
    TArray<FString> Fields;
    for (const FAssetLink& Link : Data.Links.Links)
    {
        if (Link.From.Holder == Data.Asset && Assets.FindAsset(Link.Used) == nullptr)
        {
            const int32 Mark = Link.From.Where.Find(ObjectMark);
            Fields.AddUnique(Mark == IndexNone ? Link.From.Field
                                               : FString::Format("{} of {}", Link.From.Field, Link.From.Where.Mid(Mark + ObjectMark.Len())));
        }
    }
    if (!Fields.IsEmpty())
    {
        return FString::Format("Points at an asset that is gone: {}.", FString::Join(Fields, ", "));
    }
    const FUnreadAsset* const Unread = Data.Links.Unread.FindByPredicate([&Data](const FUnreadAsset& File) { return File.Holder == Data.Asset; });
    return Unread != nullptr ? FString::Format("Cannot be read, so links may be left out: {}", Unread->Reason) : FString();
}
