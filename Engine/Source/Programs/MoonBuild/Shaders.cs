using System.Text;
using System.Text.Json;

namespace MoonBuild;

// Turns a compiled shader into C++ headers, so a program carries its shaders inside it
//
//     MoonBuild embed Sky Shaders/Sky.spv Shaders/Sky.json
static class Shaders
{
    /** Writes Name.spv.h, with the words of Spirv in the array <Name>Spirv, and Name.layout.h, with the place of each field
     *  of the shader's structs in the array <Name>Layout, which the C++ structs are checked against */
    public static void Embed(string Name, string Spirv, string Reflection)
    {
        string Base = Spirv[..^".spv".Length];
        byte[] Bytes = File.ReadAllBytes(Spirv);
        StringBuilder Words = new(Bytes.Length * 3);
        for (int Index = 0; Index + 3 < Bytes.Length; Index += 4)
        {
            Words.Append("0x").Append(BitConverter.ToUInt32(Bytes, Index).ToString("x8")).Append("u,");
        }
        Files.WriteIfChanged(Base + ".spv.h",
            $"#pragma once\n// Made from {Name}.slang while building\n#include <cstdint>\ninline constexpr uint32_t {Name}Spirv[] = {{{Words}}};\n");

        StringBuilder Lines = new();
        using JsonDocument Document = JsonDocument.Parse(File.ReadAllText(Reflection));
        if (Document.RootElement.TryGetProperty("parameters", out JsonElement Parameters))
        {
            HashSet<string> Seen = [];
            foreach (JsonElement Each in Parameters.EnumerateArray())
            {
                AddFields(Each.GetProperty("type"), Seen, Lines);
            }
        }
        Files.WriteIfChanged(Base + ".layout.h",
            $"#pragma once\n// Made from {Name}.slang while building\n#include \"Rendering/Library/FShaderLayout.h\"\n"
            + $"inline constexpr FShaderLayout::FField {Name}Layout[] = {{\n{Lines}    {{\"\", \"\", 0}},\n}};\n");
    }

    /** Adds the fields of the structs that Type holds, through pointers, arrays and buffers */
    static void AddFields(JsonElement Type, HashSet<string> Seen, StringBuilder Lines)
    {
        string Kind = Type.TryGetProperty("kind", out JsonElement Text) ? Text.GetString()! : "";
        if (Kind == "pointer")
        {
            // A pointer to a struct that holds the pointer names the struct only
            if (Type.GetProperty("valueType") is { ValueKind: JsonValueKind.Object } Value)
            {
                AddFields(Value, Seen, Lines);
            }
        }
        else if (Kind is "array" or "constantBuffer" or "parameterBlock")
        {
            AddFields(Type.GetProperty("elementType"), Seen, Lines);
        }
        else if (Kind == "struct")
        {
            string Struct = Type.GetProperty("name").GetString()!;
            if (!Seen.Add(Struct))
            {
                return;
            }
            foreach (JsonElement Field in Type.GetProperty("fields").EnumerateArray())
            {
                if (Field.TryGetProperty("binding", out JsonElement Binding) && Binding.TryGetProperty("offset", out JsonElement Offset))
                {
                    Lines.Append($"    {{\"{Struct}\", \"{Field.GetProperty("name").GetString()}\", {Offset.GetInt32()}}},\n");
                }
                AddFields(Field.GetProperty("type"), Seen, Lines);
            }
        }
    }
}
