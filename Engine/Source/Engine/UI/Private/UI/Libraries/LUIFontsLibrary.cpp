#include "UI/Libraries/LUIFontsLibrary.h"

#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "UI/Libraries/LUIFontFilesLibrary.h"
#include "UI/Libraries/LUIIconLoaderLibrary.h"

#include <imgui.h>

ImFont* LUIFontsLibrary::AddTextFont()
{
    return AddWithIcons(LUIFontFilesLibrary::GetText(), "Inter");
}

ImFont* LUIFontsLibrary::AddStrongFont()
{
    return AddWithIcons(LUIFontFilesLibrary::GetStrong(), "Inter SemiBold");
}

ImFont* LUIFontsLibrary::AddMonoFont()
{
    ImFontConfig Config;
    Config.FontDataOwnedByAtlas = false;
    return Add(LUIFontFilesLibrary::GetMono(), "JetBrains Mono", ReferenceSize, Config);
}

ImFont* LUIFontsLibrary::AddFileFont(TArrayView<const uint8> Bytes)
{
    // The atlas keeps its own copy of the bytes and frees it with itself
    void* const Copy = IM_ALLOC(static_cast<size_t>(Bytes.Num()));
    LMemoryLibrary::Copy(Copy, Bytes.GetData(), static_cast<size_t>(Bytes.Num()));
    ImFontConfig Config;
    Config.FontDataOwnedByAtlas = true;
    return Add(TArrayView<const uint8>(static_cast<const uint8*>(Copy), Bytes.Num()), "Game", ReferenceSize, Config);
}

ImFont* LUIFontsLibrary::AddWithIcons(TArrayView<const uint8> Data, FStringView Name)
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
    IconConfig.FontLoader = &LUIIconLoaderLibrary::Get();
    IconConfig.SizePixels = IconSizePerLine * ReferenceSize;
    IconConfig.GlyphOffset = ImVec2(0.0f, IconOffsetPerLine * ReferenceSize);
    IconConfig.GlyphMinAdvanceX = IconSizePerLine * ReferenceSize;
    return ImGui::GetIO().Fonts->AddFont(&IconConfig) == nullptr ? nullptr : Font;
}

ImFont* LUIFontsLibrary::Add(TArrayView<const uint8> Data, FStringView Name, float SizePixels, ImFontConfig& Config)
{
    const int32 Length = LMathLibrary::Min(Name.Len(), static_cast<int32>(sizeof(Config.Name)) - 1);
    LMemoryLibrary::Copy(Config.Name, Name.GetData(), static_cast<size_t>(Length));
    Config.Name[Length] = '\0';
    // The atlas only reads the data; it needs a mutable pointer because it can also own data
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<uint8*>(Data.GetData()), Data.Num(), SizePixels, &Config);
}
