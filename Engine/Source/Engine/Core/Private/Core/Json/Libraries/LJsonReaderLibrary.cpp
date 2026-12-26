#include "Core/Json/Libraries/LJsonReaderLibrary.h"

TResult<FJsonValue> LJsonReaderLibrary::Read(FStringView Text)
{
    int32 Position = 0;
    TResult<FJsonValue> Value = ReadValue(Text, Position, 0);
    ENGINE_RETURN_IF_ERROR(Value);
    SkipSpace(Text, Position);
    if (Position < Text.Len())
    {
        return MakeError("There is more after the value, at character {}.", Position + 1);
    }
    return Value;
}

TResult<FJsonValue> LJsonReaderLibrary::ReadValue(FStringView Text, int32& Position, int32 Depth)
{
    SkipSpace(Text, Position);
    if (Position >= Text.Len())
    {
        return MakeError("The text ends where a value should be.");
    }
    const char First = Text[Position];
    if (First == '{' || First == '[')
    {
        return ReadItems(Text, Position, Depth + 1);
    }
    FJsonValue Value;
    if (First == '"')
    {
        TResult<FString> Read = ReadString(Text, Position);
        ENGINE_RETURN_IF_ERROR(Read);
        Value.Type = EJsonType::String;
        Value.Text = Read.StealValue();
        return Value;
    }
    if (Skip(Text, Position, "null"))
    {
        return Value;
    }
    for (const FStringView Word : {FStringView("true"), FStringView("false")})
    {
        if (Skip(Text, Position, Word))
        {
            Value.Type = EJsonType::Bool;
            Value.Text = FString(Word);
            return Value;
        }
    }
    return ReadNumber(Text, Position);
}

TResult<FJsonValue> LJsonReaderLibrary::ReadItems(FStringView Text, int32& Position, int32 Depth)
{
    if (Depth > MaxDepth)
    {
        return MakeError("The values lie more than {} deep in each other.", MaxDepth);
    }
    FJsonValue Value;
    Value.Type = Text[Position] == '{' ? EJsonType::Object : EJsonType::Array;
    const bool bObject = Value.Type == EJsonType::Object;
    const FStringView End = bObject ? "}" : "]";
    ++Position;
    SkipSpace(Text, Position);
    if (Skip(Text, Position, End))
    {
        return Value;
    }
    while (true)
    {
        if (bObject)
        {
            SkipSpace(Text, Position);
            TResult<FString> Key = ReadString(Text, Position);
            ENGINE_RETURN_IF_ERROR(Key);
            SkipSpace(Text, Position);
            if (!Skip(Text, Position, ":"))
            {
                return MakeError("A colon is missing at character {}.", Position + 1);
            }
            Value.Keys.Add(Key.StealValue());
        }
        TResult<FJsonValue> Item = ReadValue(Text, Position, Depth);
        ENGINE_RETURN_IF_ERROR(Item);
        Value.Items.Add(Item.StealValue());
        SkipSpace(Text, Position);
        if (Skip(Text, Position, End))
        {
            return Value;
        }
        if (!Skip(Text, Position, ","))
        {
            return MakeError("A comma or {} is missing at character {}.", End, Position + 1);
        }
    }
}

TResult<FString> LJsonReaderLibrary::ReadString(FStringView Text, int32& Position)
{
    if (!Skip(Text, Position, "\""))
    {
        return MakeError("A text in quotes is missing at character {}.", Position + 1);
    }
    FString Value;
    while (Position < Text.Len())
    {
        const char Character = Text[Position++];
        if (Character == '"')
        {
            return Value;
        }
        if (static_cast<uint8>(Character) < 0x20)
        {
            return MakeError("A text holds a line break or another control character at character {}.", Position);
        }
        if (Character != '\\')
        {
            Value.AppendChar(Character);
            continue;
        }
        ENGINE_RETURN_IF_ERROR(ReadEscape(Text, Position, Value));
    }
    return MakeError("A text has no quote at its end.");
}

TResult<void> LJsonReaderLibrary::ReadEscape(FStringView Text, int32& Position, FString& Out)
{
    const char Kind = Position < Text.Len() ? Text[Position++] : '\0';
    switch (Kind)
    {
    case '"':  Out.AppendChar('"'); return {};
    case '\\': Out.AppendChar('\\'); return {};
    case '/':  Out.AppendChar('/'); return {};
    case 'b':  Out.AppendChar('\b'); return {};
    case 'f':  Out.AppendChar('\f'); return {};
    case 'n':  Out.AppendChar('\n'); return {};
    case 'r':  Out.AppendChar('\r'); return {};
    case 't':  Out.AppendChar('\t'); return {};
    case 'u':  break;
    default:   return MakeError("A text has an unknown escape at character {}.", Position);
    }

    // A character above 0xFFFF is written as two halves; a half alone stands for no character
    static constexpr uint32 Unknown = 0xFFFD;
    const TOptional<uint32> First = ReadHex(Text, Position);
    if (!First.IsSet())
    {
        return MakeError("Four hexadecimal digits are missing at character {}.", Position + 1);
    }
    uint32 Code = First.GetValue();
    if (Code >= 0xD800 && Code <= 0xDFFF)
    {
        int32 Next = Position;
        const TOptional<uint32> Second = Code <= 0xDBFF && Skip(Text, Next, "\\u") ? ReadHex(Text, Next) : TOptional<uint32>();
        const bool bPair = Second.IsSet() && Second.GetValue() >= 0xDC00 && Second.GetValue() <= 0xDFFF;
        Code = bPair ? 0x10000 + ((Code - 0xD800) << 10) + (Second.GetValue() - 0xDC00) : Unknown;
        Position = bPair ? Next : Position;
    }
    AddCharacter(Out, Code);
    return {};
}

TOptional<uint32> LJsonReaderLibrary::ReadHex(FStringView Text, int32& Position)
{
    if (Position + 4 > Text.Len())
    {
        return {};
    }
    uint32 Code = 0;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const char Digit = Text[Position + Index];
        uint32 Value = 0;
        if (Digit >= '0' && Digit <= '9')
        {
            Value = static_cast<uint32>(Digit - '0');
        }
        else if (Digit >= 'a' && Digit <= 'f')
        {
            Value = static_cast<uint32>(Digit - 'a') + 10;
        }
        else if (Digit >= 'A' && Digit <= 'F')
        {
            Value = static_cast<uint32>(Digit - 'A') + 10;
        }
        else
        {
            return {};
        }
        Code = Code * 16 + Value;
    }
    Position += 4;
    return Code;
}

TResult<FJsonValue> LJsonReaderLibrary::ReadNumber(FStringView Text, int32& Position)
{
    const int32 Start = Position;
    (void)Skip(Text, Position, "-");
    bool bValid = Skip(Text, Position, "0") || SkipDigits(Text, Position);
    if (bValid && Skip(Text, Position, "."))
    {
        bValid = SkipDigits(Text, Position);
    }
    if (bValid && (Skip(Text, Position, "e") || Skip(Text, Position, "E")))
    {
        (void)(Skip(Text, Position, "+") || Skip(Text, Position, "-"));
        bValid = SkipDigits(Text, Position);
    }
    if (!bValid)
    {
        return MakeError("There is no value at character {}.", Start + 1);
    }
    FJsonValue Value;
    Value.Type = EJsonType::Number;
    Value.Text = FString(Text.Mid(Start, Position - Start));
    return Value;
}

bool LJsonReaderLibrary::SkipDigits(FStringView Text, int32& Position)
{
    const int32 Start = Position;
    while (Position < Text.Len() && Text[Position] >= '0' && Text[Position] <= '9')
    {
        ++Position;
    }
    return Position > Start;
}

void LJsonReaderLibrary::SkipSpace(FStringView Text, int32& Position)
{
    while (Position < Text.Len() && (Text[Position] == ' ' || Text[Position] == '\t' || Text[Position] == '\n' || Text[Position] == '\r'))
    {
        ++Position;
    }
}

bool LJsonReaderLibrary::Skip(FStringView Text, int32& Position, FStringView Expected)
{
    if (!Text.Mid(Position, Expected.Len()).Equals(Expected))
    {
        return false;
    }
    Position += Expected.Len();
    return true;
}

void LJsonReaderLibrary::AddCharacter(FString& Out, uint32 Code)
{
    if (Code < 0x80)
    {
        Out.AppendChar(static_cast<char>(Code));
        return;
    }
    if (Code < 0x800)
    {
        Out.AppendChar(static_cast<char>(0xC0 | (Code >> 6)));
    }
    else
    {
        if (Code < 0x10000)
        {
            Out.AppendChar(static_cast<char>(0xE0 | (Code >> 12)));
        }
        else
        {
            Out.AppendChar(static_cast<char>(0xF0 | (Code >> 18)));
            Out.AppendChar(static_cast<char>(0x80 | ((Code >> 12) & 0x3F)));
        }
        Out.AppendChar(static_cast<char>(0x80 | ((Code >> 6) & 0x3F)));
    }
    Out.AppendChar(static_cast<char>(0x80 | (Code & 0x3F)));
}
