#include "UI/Library/FUIFonts.h"

#include "Misc/Library/FMemory.h"
#include "UI/Library/FUIFontFiles.h"

#include <imgui.h>

// The icons are compiled into the program, as the fonts are
static constexpr uint8 IconData[] = {
#embed "../../../Resources/Fonts/LucideIcons.ttf"
};

ImFont* FUIFonts::AddTextFont()
{
    return AddWithIcons(FUIFontFiles::GetText(), "Inter");
}

ImFont* FUIFonts::AddStrongFont()
{
    return AddWithIcons(FUIFontFiles::GetStrong(), "Inter SemiBold");
}

ImFont* FUIFonts::AddMonoFont()
{
    ImFontConfig Config;
    Config.FontDataOwnedByAtlas = false;
    return Add(FUIFontFiles::GetMono(), "JetBrains Mono", ReferenceSize, Config);
}

ImFont* FUIFonts::AddFileFont(TArrayView<const uint8> Bytes)
{
    // The atlas keeps its own copy of the bytes and frees it with itself
    void* const Copy = IM_ALLOC(static_cast<size_t>(Bytes.Num()));
    FMemory::Copy(Copy, Bytes.GetData(), static_cast<size_t>(Bytes.Num()));
    ImFontConfig Config;
    Config.FontDataOwnedByAtlas = true;
    return Add(TArrayView<const uint8>(static_cast<const uint8*>(Copy), Bytes.Num()), "Game", ReferenceSize, Config);
}

ImFont* FUIFonts::AddWithIcons(TArrayView<const uint8> Data, FStringView Name)
{
    // The text fonts have letters of their own where the icons are
    static constexpr ImWchar IconLetters[] = {0xE000, 0xF8FF, 0};
    ImFontConfig TextConfig;
    TextConfig.FontDataOwnedByAtlas = false;
    TextConfig.GlyphExcludeRanges = IconLetters;
    ImFont* const Font = Add(Data, Name, ReferenceSize, TextConfig);
    if (Font == nullptr)
    {
        return nullptr;
    }

    // Icons are as tall as the text's capitals and descenders together, centered on the line
    ImFontConfig IconConfig;
    IconConfig.MergeMode = true;
    IconConfig.FontDataOwnedByAtlas = false;
    IconConfig.GlyphOffset = ImVec2(0.0f, IconOffsetPerLine * ReferenceSize);
    IconConfig.GlyphMinAdvanceX = IconSizePerLine * ReferenceSize;
    return Add(IconData, "Icons", IconSizePerLine * ReferenceSize, IconConfig) == nullptr ? nullptr : Font;
}

ImFont* FUIFonts::Add(TArrayView<const uint8> Data, FStringView Name, float SizePixels, ImFontConfig& Config)
{
    const int32 Length = FMath::Min(Name.Len(), static_cast<int32>(sizeof(Config.Name)) - 1);
    FMemory::Copy(Config.Name, Name.GetData(), static_cast<size_t>(Length));
    Config.Name[Length] = '\0';
    // The atlas only reads the data; it needs a mutable pointer because it can also own data
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<uint8*>(Data.GetData()), Data.Num(), SizePixels, &Config);
}
