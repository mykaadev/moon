#include "UI/Library/FUIFonts.h"

#include "Misc/Library/FMemory.h"

#include <imgui.h>

// The fonts are compiled into the program, so every application has them without files
static constexpr uint8 InterRegularData[] = {
#embed "../../../Resources/Fonts/Inter-Regular.ttf"
};

static constexpr uint8 InterSemiBoldData[] = {
#embed "../../../Resources/Fonts/Inter-SemiBold.ttf"
};

static constexpr uint8 MonoData[] = {
#embed "../../../Resources/Fonts/JetBrainsMono-Regular.ttf"
};

static constexpr uint8 IconData[] = {
#embed "../../../Resources/Fonts/LucideIcons.ttf"
};

ImFont* FUIFonts::AddTextFont()
{
    return AddWithIcons(InterRegularData, "Inter");
}

ImFont* FUIFonts::AddStrongFont()
{
    return AddWithIcons(InterSemiBoldData, "Inter SemiBold");
}

ImFont* FUIFonts::AddMonoFont()
{
    ImFontConfig Config;
    return Add(MonoData, "JetBrains Mono", ReferenceSize, Config);
}

ImFont* FUIFonts::AddFileFont(const TArray<uint8>& Bytes)
{
    ImFontConfig Config;
    return Add(Bytes, "Game", ReferenceSize, Config);
}

ImFont* FUIFonts::AddWithIcons(TArrayView<const uint8> Data, FStringView Name)
{
    ImFontConfig TextConfig;
    ImFont* const Font = Add(Data, Name, ReferenceSize, TextConfig);
    if (Font == nullptr)
    {
        return nullptr;
    }

    // Icons are as tall as the text's capitals and descenders together, centered on the line
    ImFontConfig IconConfig;
    IconConfig.MergeMode = true;
    IconConfig.GlyphOffset = ImVec2(0.0f, IconOffsetPerLine * ReferenceSize);
    IconConfig.GlyphMinAdvanceX = IconSizePerLine * ReferenceSize;
    return Add(IconData, "Icons", IconSizePerLine * ReferenceSize, IconConfig) == nullptr ? nullptr : Font;
}

ImFont* FUIFonts::Add(TArrayView<const uint8> Data, FStringView Name, float SizePixels, ImFontConfig& Config)
{
    Config.FontDataOwnedByAtlas = false;
    const int32 Length = FMath::Min(Name.Len(), static_cast<int32>(sizeof(Config.Name)) - 1);
    FMemory::Copy(Config.Name, Name.GetData(), static_cast<size_t>(Length));
    Config.Name[Length] = '\0';
    // The atlas only reads the data; it needs a mutable pointer because it can also own data
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(const_cast<uint8*>(Data.GetData()), Data.Num(), SizePixels, &Config);
}
