#include "ContentBrowserPanel.h"

#include "Application/Application.h"
#include "AssetRegistry.h"
#include "AssetType.h"
#include "Assets/AssetManager.h"
#include "Commands.h"
#include "Editor.h"
#include "FileSystem/Path.h"
#include "LevelDialogs.h"
#include "Rendering/Texture.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"
#include "UI/UIContext.h"
#include "World/Components.h"
#include "WorldCommands.h"

// The id of the Content Browser panel
static constexpr FStringView ContentBrowserPanelId = "Assets.ContentBrowser";

SContentBrowserPanel::SContentBrowserPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

SContentBrowserPanel::~SContentBrowserPanel() = default;

void SContentBrowserPanel::Start()
{
    Editor.GetApplication().GetUI().GetPanels().Register({
        .Id = FString(ContentBrowserPanelId),
        .Title = "Content Browser",
        .Group = "Assets",
        .Icon = EUIIcon::Folder,
        .DefaultDock = EUIDock::Left,
        .bOpenByDefault = false,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SContentBrowserPanel::Stop()
{
    Editor.GetApplication().GetUI().GetPanels().Unregister(ContentBrowserPanelId);
    Pictures.Clear();
}

void SContentBrowserPanel::Draw()
{
    SUI::SetNextWidth(SUI::GetAvailableSize().X);
    (void)SUI::SearchBox("Search", Search, "Search assets");

    const TArray<FAssetEntry> Entries = Editor.GetApplication().GetAssets().GetRegistry().GetEntries();
    SUI::TextInFont(FString::Format("{} assets \xC2\xB7 double-click a texture to place it, a level to open it", Entries.Num()), EUIFont::Small, EUITone::Faint);

    // Tiles at least 78 px wide fill the width
    const float Gap = SUI::Scaled(6.0f);
    const float Available = SUI::GetAvailableSize().X;
    const int32 Columns = FMath::Max(1, static_cast<int32>((Available + Gap) / (SUI::Scaled(78.0f) + Gap)));
    const float TileWidth = (Available - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns);
    int32 Shown = 0;
    for (const FAssetEntry& Entry : Entries)
    {
        if (!Search.IsEmpty() && !Entry.SourcePath.Contains(Search, ECaseSensitivity::Insensitive))
        {
            continue;
        }
        if (Shown % Columns != 0)
        {
            SUI::SameLine(6.0f);
        }
        ++Shown;
        if (!DrawTile(Entry, TileWidth))
        {
            continue;
        }
        if (Entry.Type == EAssetType::Texture)
        {
            const TSharedPtr<MTexture>* const Picture = Pictures.Find(Entry.Id);
            PlaceSprite(Entry, Picture != nullptr && Picture->IsValid() ? (*Picture)->GetSize() : FVector2{100.0f, 100.0f});
        }
        else if (Entry.Type == EAssetType::Level && !Editor.IsPlaying())
        {
            // A level opens by its folder in Content
            const FString Content = FPath::Normalize(Editor.GetApplication().GetAssets().GetRegistry().GetContentDirectory());
            const FString Folder = FPath::Normalize(FPath::GetDirectory(Entry.SourcePath));
            Editor.GetLevelDialogs().Open(Folder.StartsWith(Content) ? Folder.Mid(Content.Len() + 1) : Folder);
        }
    }
    if (Shown == 0)
    {
        SUI::TextWrapped(Entries.IsEmpty() ? "The project has no assets yet. Put files in its Content folder." : "No asset matches the search.", EUITone::Faint);
    }
}

bool SContentBrowserPanel::DrawTile(const FAssetEntry& Entry, float Width)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Padding = SUI::Scaled(4.0f);
    const float PictureHeight = SUI::Scaled(48.0f);
    const float Height = Padding * 2.0f + PictureHeight + SUI::Scaled(3.0f) + SUI::GetLineHeight(EUIFont::Small) + SUI::GetLineHeight(EUIFont::Section);
    const SUICanvas Canvas(FString::Format("Asset.{}", Entry.Id.ToString()), {Width, Height});
    const FVector2 Size = Canvas.GetSize();
    const bool bSelected = Entry.Id == Selected;
    if (bSelected || Canvas.IsHovered())
    {
        Canvas.FillRect(FVector2::Zero(), Size, bSelected ? Colors.Accent.WithAlpha(46) : Colors.Hover, SUI::Scaled(4.0f));
    }

    // The picture: the texture itself, fitted, or a block with the kind of asset
    const FVector2 PictureMin{Padding, Padding};
    const FVector2 PictureMax{Size.X - Padding, Padding + PictureHeight};
    Canvas.FillRect(PictureMin, PictureMax, Colors.Picture, SUI::Scaled(3.0f));
    const FStringView TypeName = FAssetTypes::GetName(Entry.Type);
    const EUITone Tone = Entry.Type == EAssetType::Texture ? EUITone::Accent : (Entry.Type == EAssetType::Font ? EUITone::Ok : (Entry.Type == EAssetType::Data ? EUITone::Prefab : (Entry.Type == EAssetType::Level ? EUITone::Agent : EUITone::Warning)));
    if (Entry.Type == EAssetType::Texture)
    {
        TSharedPtr<MTexture>* Picture = Pictures.Find(Entry.Id);
        if (Picture == nullptr)
        {
            TResult<TSharedPtr<MTexture>> Loaded = Editor.GetApplication().GetAssets().LoadTexture(Entry.Id);
            Picture = &Pictures.Add(Entry.Id, Loaded.IsOk() ? Loaded.StealValue() : TSharedPtr<MTexture>());
        }
        if (Picture->IsValid())
        {
            const FVector2 TextureSize = (*Picture)->GetSize();
            const FVector2 Room = PictureMax - PictureMin;
            const float Scale = FMath::Min(Room.X / FMath::Max(TextureSize.X, 1.0f), Room.Y / FMath::Max(TextureSize.Y, 1.0f));
            const FVector2 Fitted = TextureSize * Scale;
            const FVector2 Min = PictureMin + (Room - Fitted) * 0.5f;
            Canvas.Image((*Picture)->GetUITextureId(), Min, Min + Fitted);
        }
    }
    else
    {
        const SUIFontScope Section(EUIFont::Section);
        const FString Glyph = FString(TypeName).ToUpper();
        const float GlyphWidth = SUI::MeasureText(Glyph, EUIFont::Section);
        Canvas.Text({(Size.X - GlyphWidth) * 0.5f, Padding + (PictureHeight - SUI::GetLineHeight(EUIFont::Section)) * 0.5f}, Glyph, SUI::GetStyle().GetToneColor(Tone));
    }

    // The name, then the kind
    const float NameTop = PictureMax.Y + SUI::Scaled(3.0f);
    {
        const SUIFontScope Small(EUIFont::Small);
        Canvas.TextInBox({Padding, NameTop}, {Size.X - Padding, NameTop + SUI::GetLineHeight(EUIFont::Small)}, FPath::GetFileName(Entry.SourcePath), Colors.Text);
    }
    {
        const SUIFontScope Section(EUIFont::Section);
        Canvas.Text({Padding, NameTop + SUI::GetLineHeight(EUIFont::Small)}, TypeName, SUI::GetStyle().GetToneColor(Tone));
    }
    if (Canvas.WasClicked())
    {
        Selected = Entry.Id;
    }
    SUI::Tooltip(Entry.SourcePath);
    return Canvas.WasDoubleClicked();
}

void SContentBrowserPanel::PlaceSprite(const FAssetEntry& Entry, FVector2 Size)
{
    // The play world changes at once
    const FString Name = FPath::GetBaseFileName(Entry.SourcePath);
    if (Editor.IsPlaying())
    {
        const FEntity Sprite = Editor.AddEntity(Editor.GetViewCenter());
        Sprite.Get<FNameComponent>().Name = Name;
        Sprite.Add<FSpriteComponent>({.Texture = Entry.Id, .Size = Size});
        return;
    }

    // The edit world changes through four commands in one transaction, which undo together
    const FScopedTransaction Transaction(Editor.GetTransactions(), FString::Format("Place {}", FPath::GetFileName(Entry.SourcePath)), EChangeSource::Editor);
    const FVector Location = Editor.GetViewCenter();
    const TOptional<FCommandResult> Created = Editor.RunCommand("entity.create", FCommandArguments().Set("name", Name).Set("location", FString::Format("[{}, {}, {}]", Location.X, Location.Y, Location.Z)));
    if (!Created.IsSet())
    {
        return;
    }
    const FString Reference = FWorldCommands::GetReference(Created->Entity);
    Editor.RunCommand("component.add", FCommandArguments().Set("entity", Reference).Set("component", "Sprite"));
    Editor.RunCommand("property.set", FCommandArguments().Set("entity", Reference).Set("path", "Sprite.Texture").Set("value", FString::Format("\"{}\"", Entry.Id.ToString())));
    Editor.RunCommand("property.set", FCommandArguments().Set("entity", Reference).Set("path", "Sprite.Size").Set("value", FString::Format("[{}, {}]", Size.X, Size.Y)));
}
