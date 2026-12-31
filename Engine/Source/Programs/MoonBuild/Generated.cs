using System.Text;
using Microsoft.CodeAnalysis.CSharp;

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
        Files.WriteIfChanged(ListFile, $"{Header}#include \"Core/Modules/Objects/MModule.h\"\n\nclass MRegistries;\n\n{Declarations}\n"
            + $"TArray<TUniquePtr<MModule>> MModule::CreateLinked()\n{{\n    TArray<TUniquePtr<MModule>> Modules;\n{Calls}    return Modules;\n}}\n\n"
            + $"TArray<FModuleContent> MModule::GetContentFolders()\n{{\n    TArray<FModuleContent> Folders;\n{Content}    return Folders;\n}}\n");
        Program.Sources.Add(ListFile);
        if (Linked.Any(Each => Each.Name == "UI"))
        {
            Program.Sources.Add(WriteLayouts(Program, Linked, Folder));
            Program.Sources.Add(WriteIcons(Program, Linked, Folder, Configuration));
        }
    }

    /** Writes the file that registers the components, behaviors, subsystems and types of kinds that Unit's headers define, and adds it to Unit */
    public static void AddFoundTypes(Unit Unit, string Folder)
    {
        bool bWorld = Unit.Name == "World";
        if (Unit.Kind is not (UnitKind.Module or UnitKind.EditorModule or UnitKind.Game) || (!bWorld && !Unit.GetLinked().Any(Each => Each.Name == "World")))
        {
            return;
        }
        StringBuilder Includes = new(), Calls = new(), Kinds = new();
        foreach (string Each in ReflectionTables.GetHeaders(Unit))
        {
            // Inner types and templates are not registered by themselves
            List<HeaderType> Found = [.. HeaderReader.Get(Each).Types.Where(Type => !Type.bInner)];
            List<HeaderType> Types = [.. Found.Where(Type => ReflectionTables.HasTable(Type, Unit))];
            List<string> Lines = [.. Found.Where(Type => !bWorld && ReflectionTables.IsSubsystem(Type, Unit)).Select(Type =>
                $"{ReflectionTables.Begin(Type.Condition)}    Types.RegisterFoundSubsystem<{Type.Qualified}>();\n{ReflectionTables.End(Type.Condition)}")];
            bool bKinds = false;
            foreach (HeaderType Type in Types)
            {
                foreach (HeaderType Kind in ReflectionTables.GetKinds(Type, Unit))
                {
                    // Files hold the name of the struct without its F
                    string Old = string.Join(", ", ReflectionTables.GetOldNames(Type).Select(Name => $"FName(\"{Name}\")"));
                    Kinds.Append($"{ReflectionTables.Begin(Type.Condition)}    Kinds.RegisterFound<{Kind.Qualified}, {Type.Qualified}>(\"{Type.Name[1..]}\", {{{Old}}});\n{ReflectionTables.End(Type.Condition)}");
                    bKinds = true;
                }
                if (bWorld)
                {
                    // Its own components and behaviors are listed in its registry, as are its subsystems, which also hides its inner ones.
                    // The module makes that registry itself, so it is not there yet when its kinds are registered
                    continue;
                }
                bool bBehavior = ReflectionTables.IsBehavior(Type, Unit);
                CheckName(Type.Name, bBehavior, Each);
                string? Function = bBehavior ? "RegisterFoundBehavior" : Type.Name.EndsWith("Component") ? "RegisterFoundComponent" : null;
                if (Function != null)
                {
                    // A type inside #if is not in every configuration
                    Lines.Add($"{ReflectionTables.Begin(Type.Condition)}    Types.{Function}<{Type.Qualified}>();\n{ReflectionTables.End(Type.Condition)}");
                }
            }
            if (Lines.Count > 0 || bKinds)
            {
                string Root = new[] { "Public", "Private/Developer", "Private" }.Select(Folder => $"{Unit.Directory}/{Folder}/").First(Each.StartsWith);
                Includes.Append($"#include \"{Each[Root.Length..]}\"\n");
                Calls.Append(string.Concat(Lines));
            }
        }
        if (Calls.Length == 0 && Kinds.Length == 0)
        {
            return;
        }
        // The file includes the registry, so the module sees World's headers
        Unit World = bWorld ? Unit : Unit.GetLinked().First(Each => Each.Name == "World");
        if (World != Unit && !Unit.GetSeen().Contains(World))
        {
            Unit.Dependencies.Add(World);
        }
        string TypesFile = $"{Folder}/{Unit.Name}Types.cpp";
        Files.WriteIfChanged(TypesFile, $"{Header}#include \"World/Registries/MComponentRegistry.h\"\n#include \"Core/Modules/Registries/MKindRegistry.h\"\n#include \"Core/Modules/Objects/MRegistries.h\"\n{Includes}\n"
            + $"void RegisterTypesOf{Unit.Name}([[maybe_unused]] MComponentRegistry& Types)\n{{\n{Calls}}}\n\n"
            + $"void RegisterModuleTypesOf{Unit.Name}(MRegistries& Registries)\n{{\n" + (bWorld ? "" : $"    RegisterTypesOf{Unit.Name}(Registries.GetRegistry<MComponentRegistry>());\n")
            + (Kinds.Length > 0 ? $"    MKindRegistry& Kinds = Registries.GetRegistry<MKindRegistry>();\n{Kinds}" : "") + "}\n");
        Unit.Sources.Add(TypesFile);
        Unit.bFoundTypes = true;
    }

    /** Files hold a behavior and a component by its name without the letter and the ending, so each has both */
    static void CheckName(string Name, bool bBehavior, string Header)
    {
        (char Letter, string Ending, string Kind) = bBehavior ? ('B', "Behavior", "a behavior") : ('C', "Component", "a component");
        if ((!bBehavior && !Name.EndsWith(Ending)) || (Name[0] == Letter && Name.EndsWith(Ending) && Name.Length > Ending.Length + 1))
        {
            return;
        }
        string Middle = Name[1..].EndsWith(Ending) ? Name[1..^Ending.Length] : Name[1..];
        throw new BuildException($"{Header}: {Name} is {Kind}, so its name starts with {Letter} and ends in {Ending}: {Letter}{Middle}{Ending}");
    }

    /** The names a project may not take, as the engine has a part with that name, and those the rule of its module cannot have */
    public static string WriteReservedNames(IEnumerable<string> Names, string Folder)
    {
        // A rule is a class: one named Game would be its own base, Module would hide the base of other rules, MoonBuild all of them,
        // and Dependencies cannot hold a field of that name. The rest are words of C#
        IEnumerable<string> RuleNames = SyntaxFacts.GetReservedKeywordKinds().Select(SyntaxFacts.GetText)
            .Concat([nameof(Game), nameof(Module), nameof(EditorModule), nameof(MoonBuild), "Dependencies", "extension", "file", "required", "scoped"]);
        string GetFunction(string Name, IEnumerable<string> Listed)
        {
            string Quoted = string.Concat(Listed.Distinct().Order(StringComparer.OrdinalIgnoreCase).Select(Each => $"        \"{Each}\",\n"));
            return $"TArrayView<const FStringView> LProjectsLibrary::{Name}()\n{{\n    static constexpr FStringView Names[] = {{\n{Quoted}    }};\n    return Names;\n}}\n";
        }
        string NamesFile = $"{Folder}/ProjectsReservedNames.cpp";
        Files.WriteIfChanged(NamesFile, $"{Header}#include \"Projects/Libraries/LProjectsLibrary.h\"\n\n{GetFunction("GetReservedNames", Names.Append("Engine"))}\n{GetFunction("GetReservedRuleNames", RuleNames)}");
        return NamesFile;
    }

    /** The licenses of others, which must go with every copy of a program */
    public static void WriteNotices(string EngineFolder, string Target)
    {
        StringBuilder Text = new("Third-party notices\n\nThis program contains code, fonts and icons from the projects below. "
            + "Their licenses ask that these notices go with every copy.\n");
        string Resources = $"{EngineFolder}/Source/Engine/UI/Resources";
        foreach (string Each in Files.Find($"{EngineFolder}/ThirdParty/Licenses", ".txt").Concat(Files.Find(Resources, "-OFL.txt", "-LICENSE.txt")))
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
        // The tests of a module are in its folder, whose layouts count once
        foreach (Unit Owner in Linked.Where(Each => !Each.IsLibrary).Prepend(Program).DistinctBy(Each => Each.Directory))
        {
            foreach (string Each in Files.Find($"{Owner.Directory}/Config/Layouts", ".ini"))
            {
                Arrays.Append($"static constexpr unsigned char LayoutPreset{Index}[] = {{\n#embed \"{Each}\"\n}};\n\n");
                Entries.Append($"        {{\"{Owner.Name}/Config/Layouts/{Path.GetFileName(Each)}\", "
                    + $"FStringView(reinterpret_cast<const char*>(LayoutPreset{Index}), sizeof(LayoutPreset{Index}))}},\n");
                ++Index;
            }
        }
        string LayoutsFile = $"{Folder}/{Program.Name}LayoutPresets.cpp";
        Files.WriteIfChanged(LayoutsFile, $"{Header}#include \"UI/Libraries/LUILayoutsLibrary.h\"\n\n{Arrays}TArrayView<const LUILayoutsLibrary::FPresetFile> "
            + $"LUILayoutsLibrary::GetPresetFiles()\n{{\n    static const FPresetFile Files[] = {{\n{Entries}    }};\n    return Files;\n}}\n");
        return LayoutsFile;
    }

    /** The PNG files in the Resources/Icons folders of Program and of its modules: where they are, or in Shipping the files themselves */
    static string WriteIcons(Unit Program, List<Unit> Linked, string Folder, Configuration Configuration)
    {
        StringBuilder Arrays = new(), Entries = new();
        int Index = 0;
        foreach (Unit Owner in Linked.Where(Each => !Each.IsLibrary).Prepend(Program).DistinctBy(Each => Each.Directory))
        {
            foreach (string Each in Files.Find($"{Owner.Directory}/Resources/Icons", ".png").Order(StringComparer.Ordinal))
            {
                string Name = $"{Path.GetFileName(Owner.Directory)}.{Path.GetFileNameWithoutExtension(Each)}";
                if (Configuration != Configuration.Shipping)
                {
                    Entries.Append($"        {{\"{Name}\", \"{Each}\", {{}}}},\n");
                    continue;
                }
                Arrays.Append($"static constexpr uint8 Icon{Index}[] = {{\n#embed \"{Each}\"\n}};\n\n");
                Entries.Append($"        {{\"{Name}\", {{}}, Icon{Index}}},\n");
                ++Index;
            }
        }
        string IconsFile = $"{Folder}/{Program.Name}Icons.cpp";
        Files.WriteIfChanged(IconsFile, $"{Header}#include \"UI/Libraries/LUIIconFilesLibrary.h\"\n\n{Arrays}TArrayView<const FUIIconFile> "
            + $"LUIIconFilesLibrary::GetAll()\n{{\n    static const FUIIconFile Icons[] = {{\n{Entries}    }};\n    return Icons;\n}}\n");
        return IconsFile;
    }
}
