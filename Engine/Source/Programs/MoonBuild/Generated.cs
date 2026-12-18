using System.Text;

namespace MoonBuild;

// The C++ files that the build writes for each program, which tell it what it is made of
static class Generated
{
    /** The folder beside a Shipping program with the content of the engine and of modules */
    public const string ShippedContent = "Modules";

    const string Header = "// Generated file. Changes are overwritten on the next build.\n\n";

    /** The main function of the game, the editor or the command-line tool of a project */
    public static string WriteMain(string File, string Include, string OtherInclude, string Call)
    {
        string Other = OtherInclude == "" ? "" : $"#include \"{OtherInclude}\"\n";
        Files.WriteIfChanged(File, $"{Header}#include \"{Include}\"\n{Other}\nint main(int ArgumentCount, char** Arguments)\n{{\n    return {Call};\n}}\n");
        return File;
    }

    /** Adds to Program its module list and panel layouts */
    public static void AddModuleList(Unit Program, List<Unit> ContentOf, string Folder, Configuration Configuration)
    {
        List<Unit> Linked = Program.GetLinked();
        if (!Linked.Any(Each => Each.Name == "Core"))
        {
            return;
        }

        // The lists include their headers
        Program.Dependencies.AddRange(Linked.Where(Each => Each.Name is "Core" or "UI" && !Program.Dependencies.Contains(Each)));
        StringBuilder Declarations = new(), Calls = new(), Content = new();
        foreach (Unit Each in Linked.Where(Each => HasStartupCode(Each) || Each.bFoundTypes))
        {
            if (HasStartupCode(Each))
            {
                Declarations.Append($"TUniquePtr<MModule> CreateModule{Each.Name}();\n");
                Calls.Append($"    Modules.Add(CreateModule{Each.Name}());\n");
            }
            else
            {
                Calls.Append("    Modules.Add(MakeUnique<MModule>());\n");
            }
            Calls.Append($"    Modules.Last()->Name = \"{Each.Name}\";\n");
            if (Each.bFoundTypes)
            {
                Declarations.Append($"void RegisterModuleTypesOf{Each.Name}(MRegistries& Registries);\n");
                Calls.Append($"    Modules.Last()->RegisterTypes = &RegisterModuleTypesOf{Each.Name};\n");
            }
        }
        foreach (Unit Each in ContentOf.Where(HasContent))
        {
            // A Shipping program has its files beside it, and no path of this computer inside it
            string Place = Configuration == Configuration.Shipping ? $"{ShippedContent}/{Each.Name}" : $"{Each.Directory}/Content";
            Content.Append($"    Folders.Add({{\"{Each.Name}\", \"{Place}\"}});\n");
        }
        string ListFile = $"{Folder}/{Program.Name}Modules.cpp";
        Files.WriteIfChanged(ListFile, $"{Header}#include \"Modules/MModule.h\"\n\nclass MRegistries;\n\n{Declarations}\n"
            + $"TArray<TUniquePtr<MModule>> MModule::CreateLinked()\n{{\n    TArray<TUniquePtr<MModule>> Modules;\n{Calls}    return Modules;\n}}\n\n"
            + $"TArray<FModuleContent> MModule::GetContentFolders()\n{{\n    TArray<FModuleContent> Folders;\n{Content}    return Folders;\n}}\n");
        Program.Sources.Add(ListFile);
        if (Linked.Any(Each => Each.Name == "UI"))
        {
            Program.Sources.Add(WriteLayouts(Program, Linked, Folder));
        }
    }

    /** Writes the file that registers the components and behaviors Unit's headers define, and adds it to Unit */
    public static void AddFoundTypes(Unit Unit, string Folder, Configuration Configuration)
    {
        // World's own parts are listed in its registry, which also hides its inner components
        if (Unit.Kind is not (UnitKind.Module or UnitKind.EditorModule or UnitKind.Game) || Unit.Name == "World" || !Unit.GetLinked().Any(Each => Each.Name == "World"))
        {
            return;
        }
        StringBuilder Includes = new(), Calls = new();
        foreach (string Root in new[] { $"{Unit.Directory}/Public", $"{Unit.Directory}/Private" })
        {
            IEnumerable<string> Headers = Files.Find(Root, ".h").Where(Each => Configuration != Configuration.Shipping || !Each.Contains("/Private/Developer/"));
            foreach (string Each in Headers.Order(StringComparer.Ordinal))
            {
                string Text = File.ReadAllText(Each);
                if (!Text.Contains("MPROPERTY") && !Text.Contains("MBehavior"))
                {
                    continue;
                }
                List<string> Names = FindTypes(Text);
                if (Names.Count == 0)
                {
                    continue;
                }
                Includes.Append($"#include \"{Each[(Root.Length + 1)..]}\"\n");
                foreach (string Name in Names)
                {
                    Calls.Append(Name.StartsWith('M') ? $"    Types.RegisterFoundBehavior<{Name}>();\n" : $"    Types.RegisterFoundComponent<{Name}>();\n");
                }
            }
        }
        if (Calls.Length == 0)
        {
            return;
        }
        // The file includes the registry, so the module sees World's headers
        Unit World = Unit.GetLinked().First(Each => Each.Name == "World");
        if (!Unit.GetSeen().Contains(World))
        {
            Unit.Dependencies.Add(World);
        }
        string TypesFile = $"{Folder}/{Unit.Name}Types.cpp";
        Files.WriteIfChanged(TypesFile, $"{Header}#include \"Components/MComponentRegistry.h\"\n#include \"Modules/MRegistries.h\"\n{Includes}\n"
            + $"void RegisterTypesOf{Unit.Name}(MComponentRegistry& Types)\n{{\n{Calls}}}\n\n"
            + $"void RegisterModuleTypesOf{Unit.Name}(MRegistries& Registries)\n{{\n    RegisterTypesOf{Unit.Name}(Registries.GetRegistry<MComponentRegistry>());\n}}\n");
        Unit.Sources.Add(TypesFile);
        Unit.bFoundTypes = true;
    }

    /** The M classes and F...Component structs that Text defines at the start of a line, not in a template */
    static List<string> FindTypes(string Text)
    {
        List<string> Names = [];
        string[] Lines = Text.Split('\n');
        for (int Index = 0; Index < Lines.Length; ++Index)
        {
            string Line = Lines[Index].TrimEnd();
            string Kind = Line.StartsWith("class ") ? "class " : Line.StartsWith("struct ") ? "struct " : "";
            if (Kind == "" || Line.EndsWith(';') || (Index > 0 && Lines[Index - 1].TrimStart().StartsWith("template")))
            {
                continue;
            }
            string Name = ReadName(Line[Kind.Length..]);
            if ((Name.StartsWith('M') && Name.Length > 1 && char.IsUpper(Name[1])) || (Name.StartsWith('F') && Name.EndsWith("Component")))
            {
                Names.Add(Name);
            }
        }
        return Names;
    }

    /** The name at the start of Rest, after an MSTRUCT(...) whose strings may hold brackets */
    static string ReadName(string Rest)
    {
        int Place = 0;
        if (Rest.StartsWith("MSTRUCT("))
        {
            int Depth = 0;
            bool bInString = false;
            for (; Place < Rest.Length; ++Place)
            {
                char Each = Rest[Place];
                if (bInString)
                {
                    bInString = !(Each == '"' && Rest[Place - 1] != '\\');
                }
                else if (Each == '"')
                {
                    bInString = true;
                }
                else if (Each == '(')
                {
                    ++Depth;
                }
                else if (Each == ')' && --Depth == 0)
                {
                    ++Place;
                    break;
                }
            }
        }
        string After = Rest[Place..].TrimStart();
        int End = 0;
        while (End < After.Length && (char.IsLetterOrDigit(After[End]) || After[End] == '_'))
        {
            ++End;
        }
        return After[..End];
    }

    /** The names a project may not take, as the engine has a part with that name */
    public static string WriteReservedNames(IEnumerable<string> Names, string Folder)
    {
        string Quoted = string.Concat(Names.Append("Engine").Distinct().Order(StringComparer.OrdinalIgnoreCase).Select(Each => $"        \"{Each}\",\n"));
        string NamesFile = $"{Folder}/ProjectsReservedNames.cpp";
        Files.WriteIfChanged(NamesFile, $"{Header}#include \"Projects/Library/FProjects.h\"\n\nTArrayView<const FStringView> FProjects::GetReservedNames()\n{{\n"
            + $"    static constexpr FStringView Names[] = {{\n{Quoted}    }};\n    return Names;\n}}\n");
        return NamesFile;
    }

    /** The licenses of others, which must go with every copy of a program */
    public static void WriteNotices(string EngineFolder, string Target)
    {
        StringBuilder Text = new("Third-party notices\n\nThis program contains code, fonts and icons from the projects below. "
            + "Their licenses ask that these notices go with every copy.\n");
        string Fonts = $"{EngineFolder}/Source/Engine/UI/Resources/Fonts";
        foreach (string Each in Files.Find($"{EngineFolder}/ThirdParty/Licenses", ".txt").Concat(Files.Find(Fonts, "-OFL.txt", "-LICENSE.txt")))
        {
            Text.Append($"\n\n==================== {Path.GetFileName(Each).Split('.')[0]} ====================\n\n{File.ReadAllText(Each)}");
        }
        Files.WriteIfChanged($"{Target}/ThirdPartyNotices.txt", Text.ToString());
    }

    public static bool HasStartupCode(Unit Unit) => File.Exists($"{Unit.Directory}/Private/M{Unit.Name}Module.cpp");

    public static bool HasContent(Unit Unit) => !Unit.IsLibrary && Files.Find($"{Unit.Directory}/Content").Count > 0;

    /** The preset layouts in the Config/Layouts folders of Program and of its modules */
    static string WriteLayouts(Unit Program, List<Unit> Linked, string Folder)
    {
        StringBuilder Arrays = new(), Entries = new();
        int Index = 0;
        foreach (Unit Owner in Linked.Where(Each => !Each.IsLibrary).Prepend(Program))
        {
            foreach (string Each in Files.Find($"{Owner.Directory}/Config/Layouts", ".toml"))
            {
                Arrays.Append($"static constexpr unsigned char LayoutPreset{Index}[] = {{\n#embed \"{Each}\"\n}};\n\n");
                Entries.Append($"        {{\"{Owner.Name}/Config/Layouts/{Path.GetFileName(Each)}\", "
                    + $"FStringView(reinterpret_cast<const char*>(LayoutPreset{Index}), sizeof(LayoutPreset{Index}))}},\n");
                ++Index;
            }
        }
        string LayoutsFile = $"{Folder}/{Program.Name}LayoutPresets.cpp";
        Files.WriteIfChanged(LayoutsFile, $"{Header}#include \"UI/Library/FUILayouts.h\"\n\n{Arrays}TArrayView<const FUILayouts::FPresetFile> "
            + $"FUILayouts::GetPresetFiles()\n{{\n    static const FPresetFile Files[] = {{\n{Entries}    }};\n    return Files;\n}}\n");
        return LayoutsFile;
    }
}
