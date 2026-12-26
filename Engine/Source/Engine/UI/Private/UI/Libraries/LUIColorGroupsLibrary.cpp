#include "UI/Libraries/LUIColorGroupsLibrary.h"

FStringView LUIColorGroupsLibrary::GetGroup(FStringView Name)
{
    if (Name == "Accent" || Name == "OnAccent")
    {
        return "Accent";
    }
    if (Name == "Ok" || Name == "Warning" || Name == "Error" || Name == "Special" || Name.StartsWith("Missing"))
    {
        return "Status";
    }
    if (Name.StartsWith("Text") || Name == "Code")
    {
        return "Text";
    }
    if (Name.StartsWith("Type") || Name.StartsWith("Entity") || Name.StartsWith("Folder"))
    {
        return "Kinds";
    }
    if (Name.StartsWith("Hue"))
    {
        return "Hues";
    }
    if (Name.StartsWith("Axis"))
    {
        return "Axes";
    }
    if (Name.StartsWith("Chip"))
    {
        return "Chips";
    }
    if (Name.StartsWith("Line") || Name.EndsWith("Line"))
    {
        return "Lines";
    }
    return "Surfaces";
}

const TArray<FStringView>& LUIColorGroupsLibrary::GetGroups()
{
    static const TArray<FStringView> Groups = {"Surfaces", "Lines", "Text", "Accent", "Status", "Kinds", "Hues", "Axes", "Chips"};
    return Groups;
}

const TArray<FUIAccent>& LUIColorGroupsLibrary::GetAccents()
{
    static const TArray<FUIAccent> Accents = {
        FUIAccent("Blue", FColor::FromHex(0x86A9F4)),
        FUIAccent("Iris", FColor::FromHex(0xA29BF5)),
        FUIAccent("Azure", FColor::FromHex(0x5FB4F0)),
        FUIAccent("Silver", FColor::FromHex(0xB8C0CC)),
    };
    return Accents;
}

bool LUIColorGroupsLibrary::IsTextColor(FStringView Name)
{
    return GetGroup(Name) == "Text" && Name != "TextDim" && Name != "TextQuiet";
}
