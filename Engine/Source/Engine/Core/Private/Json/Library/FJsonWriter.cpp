#include "Json/Library/FJsonWriter.h"

#include <cmath>

FString FJsonWriter::String(FStringView Text)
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
        case '\b': Quoted.Append("\\b"); break;
        case '\f': Quoted.Append("\\f"); break;
        default:
            if (static_cast<uint8>(Character) < 0x20)
            {
                Quoted.Append(FString::Format("\\u{:04x}", static_cast<uint8>(Character)));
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

FString FJsonWriter::Integer(int64 Value)
{
    return FString::Format("{}", Value);
}

FString FJsonWriter::Number(double Value)
{
    return std::isfinite(Value) ? FString::Format("{}", Value) : Null();
}

FString FJsonWriter::Bool(bool bValue)
{
    return bValue ? FString("true") : FString("false");
}

FString FJsonWriter::Null()
{
    return "null";
}

FString FJsonWriter::Array(TArrayView<const FString> Values)
{
    FString Text("[");
    for (int32 Index = 0; Index < Values.Num(); ++Index)
    {
        Text += Index > 0 ? FString(",") : FString();
        Text += Values[Index];
    }
    Text += "]";
    return Text;
}

FString FJsonWriter::Array(std::initializer_list<FString> Values)
{
    return Array(TArrayView<const FString>(Values.begin(), static_cast<int32>(Values.size())));
}

FString FJsonWriter::Object(TArrayView<const FJsonField> Fields)
{
    FString Text("{");
    for (int32 Index = 0; Index < Fields.Num(); ++Index)
    {
        Text += Index > 0 ? FString(",") : FString();
        Text += String(Fields[Index].Key);
        Text += ":";
        Text += Fields[Index].Value;
    }
    Text += "}";
    return Text;
}

FString FJsonWriter::Object(std::initializer_list<FJsonField> Fields)
{
    return Object(TArrayView<const FJsonField>(Fields.begin(), static_cast<int32>(Fields.size())));
}
