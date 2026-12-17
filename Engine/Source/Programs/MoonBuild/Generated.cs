using System.Text;

namespace MoonBuild;

// The C++ files that the build writes for each program, which tell it what it is made of
static class Generated
{
    /** The folder beside a Shipping program with the content of the engine and of modules; the game's own is in Content */
    public const string ShippedContent = "Modules";

    const string Header = "// Generated file. Changes are overwritten on the next build.\n\n";

    /** The main function of the game, the editor or the command-line tool of a project */
    public static string WriteMain(string File, string Include, string OtherInclude, string Call)
    {
        string Other = OtherInclude == "" ? "" : $"#include \"{OtherInclude}\"\n";
        Files.WriteIfChanged(File, $"{Header}#include \"{Include}\"\n{Other}\nint main(int ArgumentCount, char** Arguments)\n{{\n    return {Call};\n}}\n");
        return File;
    }

    /** Adds to Program the list of its modules, and the layouts of panels they bring when it has a user interface. Content
     *  comes from the modules in ContentOf: an editor shows what its game finds */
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
        foreach (Unit Each in Linked.Where(HasStartupCode))
        {
            Declarations.Append($"TUniquePtr<MModule> CreateModule{Each.Name}();\n");
            Calls.Append($"    Modules.Add(CreateModule{Each.Name}());\n    Modules.Last()->Name = \"{Each.Name}\";\n");
        }
        foreach (Unit Each in ContentOf.Where(HasContent))
        {
            // A Shipping program has its files beside it, and no path of this computer inside it
            string Place = Configuration == Configuration.Shipping ? $"{ShippedContent}/{Each.Name}" : $"{Each.Directory}/Content";
            Content.Append($"    Folders.Add({{\"{Each.Name}\", \"{Place}\"}});\n");
        }
        string ListFile = $"{Folder}/{Program.Name}Modules.cpp";
        Files.WriteIfChanged(ListFile, $"{Header}#include \"Modules/MModule.h\"\n\n{Declarations}\n"
            + $"TArray<TUniquePtr<MModule>> MModule::CreateLinked()\n{{\n    TArray<TUniquePtr<MModule>> Modules;\n{Calls}    return Modules;\n}}\n\n"
            + $"TArray<FModuleContent> MModule::GetContentFolders()\n{{\n    TArray<FModuleContent> Folders;\n{Content}    return Folders;\n}}\n");
        Program.Sources.Add(ListFile);
        if (Linked.Any(Each => Each.Name == "UI"))
        {
            Program.Sources.Add(WriteLayouts(Program, Linked, Folder));
        }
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
