#include "Editor/ReferencesPanel/Libraries/LReferencesLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Objects/MUIContext.h"

// What stands between a scene and its object in the place of a link
static constexpr FStringView ObjectMark = " \xE2\x80\xBA ";

// The most names that a sentence lists
static constexpr int32 MaxNames = 5;

void LReferencesLibrary::RegisterCommands(MEditorTool& Tool, FReferencesData& Data, MEditor& Editor)
{
    FCommandDesc Command("asset.references", "Show References");
    Command.Category = "Asset";
    Command.Description = "Shows, as a graph, what uses the selected asset and what it uses.";
    Command.Inputs = {FCommandInput::MakeOptional(
        "asset", "asset", "The asset's name, its path in Content, or its id; left out, the selected one")};
    Command.Run = [&Data, &Editor](const FCommandArguments& Arguments) -> TResult<FCommandResult>
    {
        const FString* const Named = Arguments.FindArgument("asset");
        const TResult<FAssetId> Asset = FindAsset(Editor, Named != nullptr ? FStringView(*Named) : FStringView());
        ENGINE_RETURN_IF_ERROR(Asset);
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::References);
        Refresh(Data, Editor);
        Show(Data, Editor, *Asset);
        return FCommandResult(FString::Format("{} is used by {} and uses {}.", Data.Picture.Nodes[0].Title,
            FindUserNames(Data, Editor).Num(), GetNames(Data, 1).Num()));
    };
    Tool.RegisterCommand(MoveTemp(Command));
}

TResult<FAssetId> LReferencesLibrary::FindAsset(IEditorContext& Editor, FStringView Name)
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const TResult<FAssetEntry> Entry = Assets.Resolve(Name.IsEmpty() ? Editor.GetBrowsedAsset().ToString() : FString(Name));
    if (Entry.IsError())
    {
        return Name.IsEmpty() ? MakeError("Select an asset in the Content Browser, or name one.") : Entry.GetError();
    }
    return Entry->Id;
}

TResult<FGraphPicture> LReferencesLibrary::MakeGraph(IEditorContext& Editor, FStringView Subject)
{
    const TResult<FAssetId> Asset = FindAsset(Editor, Subject);
    ENGINE_RETURN_IF_ERROR(Asset);
    FReferencesData Data;
    Data.Asset = *Asset;
    Refresh(Data, static_cast<MEditor&>(Editor));
    return MoveTemp(Data.Picture);
}

void LReferencesLibrary::Update(FReferencesData& Data, MEditor& Editor)
{
    if (Data.ScanCount != Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetScanCount())
    {
        Refresh(Data, Editor);
    }
}

void LReferencesLibrary::Refresh(FReferencesData& Data, MEditor& Editor)
{
    Data.ScanCount = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetScanCount();
    Data.Links = LAssetCommandsLibrary::FindLinks(Editor.GetAuthoringContext());
    if (!Data.Asset.IsValid())
    {
        Data.Asset = Editor.GetBrowsedAsset();
    }
    Build(Data, Editor);
}

void LReferencesLibrary::Show(FReferencesData& Data, MEditor& Editor, FAssetId Asset)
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
    Data.ViewState = FGraphViewState();
    Build(Data, Editor);
}

void LReferencesLibrary::GoBack(FReferencesData& Data, MEditor& Editor)
{
    if (!Data.Back.IsEmpty())
    {
        Data.Asset = Data.Back.Last();
        Data.Back.RemoveAt(Data.Back.Num() - 1);
        Data.ViewState = FGraphViewState();
        Build(Data, Editor);
    }
}

void LReferencesLibrary::Build(FReferencesData& Data, MEditor& Editor)
{
    Data.Picture = FGraphPicture();
    if (!Data.Asset.IsValid())
    {
        return;
    }
    Data.Picture.LeftLabel = "Used by";
    Data.Picture.RightLabel = "Uses";
    FGraphNodeView Main = MakeNode(Editor, Data.Asset, "");
    Main.Id = Data.Asset.ToString();
    Main.bMain = true;
    Data.Picture.Nodes.Add(MoveTemp(Main));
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

void LReferencesLibrary::AddColumn(FReferencesData& Data, MEditor& Editor, int32 Column)
{
    const bool bUsers = Column < 0;
    const int32 Inner = bUsers ? Column + 1 : Column - 1;
    TArray<FGraphNodeView>& Nodes = Data.Picture.Nodes;
    const int32 Before = Nodes.Num();

    // Thousands of assets can use one, so the links of all nearer boxes are found in one pass
    TMap<FAssetId, TArray<const FAssetLink*>> LinksOf;
    for (const FGraphNodeView& Node : Nodes)
    {
        if (Node.Column == Inner && Node.Asset.IsValid())
        {
            LinksOf.FindOrAdd(Node.Asset);
        }
    }
    for (const FAssetLink& Link : Data.Links.Links)
    {
        TArray<const FAssetLink*>* const Links = LinksOf.Find(bUsers ? Link.Used : Link.From.Holder);
        if (Links != nullptr && (bUsers ? Link.From.Holder : Link.Used) != Data.Asset)
        {
            Links->Add(&Link);
        }
    }

    // An asset has one box in a column, however many links it has. A place that is no asset is told by its name
    TMap<FString, int32> Boxes;
    for (int32 Near = 0; Near < Before; ++Near)
    {
        if (Nodes[Near].Column != Inner || !Nodes[Near].Asset.IsValid())
        {
            continue;
        }
        TSet<int32> Joined;
        for (const FAssetLink* const Link : LinksOf.FindChecked(Nodes[Near].Asset))
        {
            const FAssetId Id = bUsers ? Link->From.Holder : Link->Used;
            FGraphNodeView Node = MakeNode(Editor, Id, Link->From.Where);
            const FString Key = Id.IsValid() ? Id.ToString() : Node.Title;
            const int32* const Known = Boxes.Find(Key);
            const int32 Index = Known != nullptr ? *Known : Nodes.Num();
            if (Known == nullptr)
            {
                // The same asset can stand on both sides
                Node.Id = FString::Format("{}/{}", Column, Key);
                Node.Column = Column;
                Node.Row = Boxes.Num();
                Nodes.Add(MoveTemp(Node));
                Boxes.Add(Key, Index);
            }
            const FString Field = FString::Format("\n{}", Link->From.Field);
            if (FString& Tooltip = Nodes[Index].Tooltip; !Tooltip.Contains(Field))
            {
                Tooltip.Append(Field);
            }
            if (Joined.Add(Index))
            {
                FGraphLinkView Line = bUsers ? FGraphLinkView(Index, Near) : FGraphLinkView(Near, Index);
                Line.bStrong = Near == 0;
                Data.Picture.Links.Add(Line);
            }
        }
    }
}

FGraphNodeView LReferencesLibrary::MakeNode(MEditor& Editor, FAssetId Id, FStringView Where)
{
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    FGraphNodeView Node;
    Node.Asset = Id;
    Node.Icon = EUIIcon::File;
    if (const FAssetEntry* const Entry = Id.IsValid() ? Assets.FindAsset(Id) : nullptr)
    {
        const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry->Type);
        Node.Title = MAssetRegistry::GetDisplayName(*Entry);
        Node.Detail = Assets.GetLabel(Entry->Type);
        Node.Tooltip = Assets.GetDisplayPath(*Entry);
        Node.Hue = Type != nullptr ? Type->Hue : EUIHue::Gray;
        Node.Icon = Type != nullptr ? Type->Icon : EUIIcon::File;
    }
    else if (Id.IsValid())
    {
        Node.bBroken = true;
        Node.Title = Id.ToString();
        Node.Detail = "Missing";
        Node.Tooltip = "No asset file has this id: the asset was deleted, or its file is not in Content";
        Node.Icon = EUIIcon::TriangleAlert;
    }
    else
    {
        // The untitled scene names the object after a mark; the box is for all of it
        const int32 Mark = Where.Find(ObjectMark);
        Node.Title = FString(Mark == IndexNone ? Where : Where.Left(Mark));
        Node.Detail = Mark == IndexNone ? "Project file" : "Not saved yet";
        Node.Tooltip = Node.Title;
    }
    return Node;
}

TArray<FString> LReferencesLibrary::GetNames(const FReferencesData& Data, int32 Column)
{
    TArray<FString> Names;
    for (const FGraphNodeView& Node : Data.Picture.Nodes)
    {
        if (Node.Column == Column)
        {
            Names.Add(Node.Title);
        }
    }
    return Names;
}

TArray<FString> LReferencesLibrary::FindUserNames(const FReferencesData& Data, MEditor& Editor)
{
    TArray<FString> Names;
    TSet<FString> Known;
    for (const FAssetLink& Link : Data.Links.Links)
    {
        if (Link.Used == Data.Asset)
        {
            FString Name = MakeNode(Editor, Link.From.Holder, Link.From.Where).Title;
            if (Known.Add(Name))
            {
                Names.Add(MoveTemp(Name));
            }
        }
    }
    return Names;
}

FString LReferencesLibrary::DescribeDelete(const FReferencesData& Data, MEditor& Editor)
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

FString LReferencesLibrary::DescribeProblem(const FReferencesData& Data, MEditor& Editor)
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
