#include "Toml/Library/FTomlWriter.h"

FString FTomlWriter::Table(FStringView Name, bool bFirst)
{
    return FString::Format("{}[{}]\n", bFirst ? "" : "\n", Name);
}

FString FTomlWriter::Line(FStringView Name, FStringView Value)
{
    return FString::Format("{} = {}\n", Key(Name), Value);
}

FString FTomlWriter::Key(FStringView Name)
{
    bool bBare = !Name.IsEmpty();
    for (const char Character : Name)
    {
        const bool bAllowed = (Character >= 'a' && Character <= 'z') || (Character >= 'A' && Character <= 'Z') || (Character >= '0' && Character <= '9') || Character == '_' || Character == '-';
        bBare = bBare && bAllowed;
    }
    return bBare ? FString(Name) : String(Name);
}

FString FTomlWriter::String(FStringView Text)
{
    FString Quoted("\"");
    for (const char Character : Text)
    {
        switch (Character)
        {
        case '"':  Quoted.Append("\\\""); break;
        case '\\': Quoted.Append("\\\\"); break;
        case '\n': Quoted.Append("\\n"); break;
        case '\r': Quoted.Append("\\r"); break;
        case '\t': Quoted.Append("\\t"); break;
        default:
            if (static_cast<uint8>(Character) < 0x20 || Character == 0x7F)
            {
                Quoted.Append(FString::Format("\\u{:04X}", static_cast<uint8>(Character)));
            }
            else
            {
                Quoted.AppendChar(Character);
            }
            break;
        }
    }
    Quoted.AppendChar('"');
    return Quoted;
}

FString FTomlWriter::Integer(int64 Value)
{
    return FString::Format("{}", Value);
}

FString FTomlWriter::Bool(bool bValue)
{
    return bValue ? FString("true") : FString("false");
}

FString FTomlWriter::Strings(TArrayView<const FString> Values)
{
    FString Text("[");
    for (int32 Index = 0; Index < Values.Num(); ++Index)
    {
        Text += Index > 0 ? FString(", ") : FString();
        Text += String(Values[Index]);
    }
    Text += "]";
    return Text;
}
