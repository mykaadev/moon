using System.Text.RegularExpressions;

namespace MoonBuild;

// The engine, or a project on top of it, as units checked against what their files include
partial class SourceTree
{
    /** The folder of the engine or of the project, and the one for what the build makes of it */
    public readonly string Folder;
    public readonly string BuildFolder;

    /** The engine's tree; itself for the engine */
    public readonly SourceTree Engine;

    /** The project's name; null for the engine */
    public readonly string? ProjectName;

    public readonly Configuration Configuration;

    /** The units of this tree alone, and those with the ones below, by name */
    public readonly List<Unit> Units = [];
    public readonly Dictionary<string, Unit> Known = [];

    /** The module that a header in a Public folder belongs to, by how one includes it */
    readonly Dictionary<string, Unit> Headers = [];

    /** The includes of each file read so far */
    readonly Dictionary<string, List<string>> Includes = [];

    public SourceTree(string Folder, SourceTree? Engine, Configuration Configuration)
    {
        this.Folder = Folder;
        this.Engine = Engine ?? this;
        this.Configuration = Configuration;
        BuildFolder = $"{Folder}/Intermediate/Build/{Configuration}";
        if (Engine != null)
        {
            ProjectName = Path.GetFileNameWithoutExtension(FindProjectFile(Folder));
            Known = new(Engine.Known);
            Headers = new(Engine.Headers);
        }
        List<string> RuleFiles = FindRules();
        Dictionary<string, Rule> Rules = RuleLoader.Load(RuleFiles, $"{Folder}/Intermediate/Build");
        AddUnits(RuleFiles, Rules);
        foreach (Unit Each in Units.ToList())
        {
            Resolve(Each, Rules[Each.Name]);
        }
        List<string> Wrong = [];
        foreach (Unit Each in Units.Where(Each => !Each.IsLibrary))
        {
            Each.GetLinked();
            CheckIncludes(Each, Wrong);
        }
        if (Wrong.Count > 0)
        {
            throw new BuildException(string.Join("\n", Wrong));
        }

        // A Shipping build is for players, so it has nothing of the editor to test
        foreach (Unit Each in Units.Where(Each => Each.Kind is UnitKind.Module or UnitKind.Game || (Each.Kind == UnitKind.EditorModule && Configuration != Configuration.Shipping)).ToList())
        {
            AddTests(Each);
        }
    }

    /** The .project file of Folder, or Folder itself when it is one */
    public static string FindProjectFile(string Folder)
    {
        string[] Found = Directory.Exists(Folder) ? Directory.GetFiles(Folder, "*.project") : [];
        return Found.Length == 1 ? Files.Full(Found[0]) : throw new BuildException($"There must be one .project file in {Folder}; there are {Found.Length}.");
    }

    /** True when the project in Folder has C++ of its own; one without it needs no build */
    public static bool HasCode(string Folder) => Directory.Exists($"{Folder}/Source") && Directory.GetDirectories($"{Folder}/Source").Any(Each => Directory.GetFiles(Each, "*.cs").Length > 0);

    /** The modules of this tree that have the right kind for a game, or for its editor too */
    public IEnumerable<Unit> GetModules(bool bForEditor) =>
        Units.Where(Each => Each.Kind is UnitKind.Module or UnitKind.Game || (bForEditor && Each.Kind == UnitKind.EditorModule));

    /** Adds a program of the generated file Main that uses Modules */
    public Unit AddProgram(string Name, string FileName, string Main, IEnumerable<Unit> Modules)
    {
        Unit Program = new(Name, UnitKind.Program, Folder, this);
        Program.FileName = FileName;
        Program.Dependencies.AddRange(Modules.Distinct());
        Program.Sources.Add(Main);
        Units.Add(Program);
        return Program;
    }

    List<string> FindRules()
    {
        List<string> Found = [];
        if (ProjectName == null)
        {
            Found.Add($"{Folder}/ThirdParty/Libraries.cs");
        }
        List<string> Folders = ProjectName != null ? [.. Directory.GetDirectories($"{Folder}/Source")]
            : [.. Directory.GetDirectories($"{Folder}/Source").SelectMany(Directory.GetDirectories), .. Templates.Write(this)];
        Folders.Sort(StringComparer.Ordinal);
        foreach (string Each in Folders.Where(Each => Directory.GetFiles(Each, "*.csproj").Length == 0))
        {
            Found.AddRange(Directory.GetFiles(Each, "*.cs").Select(Name => Files.Full(Name)));
        }
        return Found;
    }

    void AddUnits(List<string> RuleFiles, Dictionary<string, Rule> Rules)
    {
        foreach (Library Each in Rules.Values.OfType<Library>())
        {
            Add(Libraries.Make(Each, this));
        }
        foreach (string RuleFile in RuleFiles.Where(Each => !Each.EndsWith("/Libraries.cs")))
        {
            string Name = Path.GetFileNameWithoutExtension(RuleFile);
            if (!Rules.TryGetValue(Name, out Rule? Rule))
            {
                throw new BuildException($"{RuleFile}: the class must have the name of the file: class {Name} : Module");
            }
            RuleLoader.CheckFields(Rule, ["Dependencies", "System"]);
            UnitKind Kind = Rule switch
            {
                Game => UnitKind.Game,
                EditorModule => UnitKind.EditorModule,
                Program => UnitKind.Program,
                _ => UnitKind.Module,
            };
            AddModule(Name, Kind, Path.GetDirectoryName(RuleFile)!.Replace('\\', '/'));
        }
    }

    void AddModule(string Name, UnitKind Kind, string Place)
    {
        Unit Unit = new(Name, Kind, Place, this);
        bool bShipping = Configuration == Configuration.Shipping;
        Unit.Sources.AddRange(Files.Find($"{Place}/Private", ".cpp").Where(Each => !bShipping || !Each.Contains("/Private/Developer/")));
        if (Unit.Sources.Count == 0)
        {
            throw new BuildException($"{Name} has no .cpp file in {Place}/Private");
        }
        if (Directory.Exists($"{Place}/Public"))
        {
            Unit.Include.Add($"{Place}/Public");
        }
        Unit.PrivateInclude.Add($"{Place}/Private");
        if (Directory.Exists($"{Place}/Private/Developer"))
        {
            // What a Shipping program leaves out has a folder of its own, which is not part of an include. It compiles none of the sources
            // there, but a header can say what it gets in their place
            Unit.PrivateInclude.Add($"{Place}/Private/Developer");
        }
        Unit.Views.AddRange(Files.Find(Place, ".natvis"));
        if (Kind == UnitKind.EditorModule)
        {
            // Build & Run starts the engine's build
            Unit.PrivateDefines.Add($"ENGINE_DIRECTORY=\"{Engine.Folder}\"");
        }

        // A shader that others only import has no entry
        Unit.Shaders.AddRange(Files.Find($"{Place}/Shaders", ".slang").Where(Each => File.ReadAllText(Each).Contains("[shader(")));
        if (Unit.Shaders.Count > 0)
        {
            Unit.PrivateInclude.Add($"{BuildFolder}/Generated");
            if (!bShipping)
            {
                // The program compiles changed shaders again while it runs
                Unit.PrivateDefines.Add($"ENGINE_SHADER_DIRECTORY=\"{Place}/Shaders\"");
                Unit.PrivateDefines.Add($"ENGINE_SHADER_COMPILER=\"{Toolchain.GetShaderCompiler(Engine.Folder)}\"");
            }
        }
        Add(Unit);
        foreach (string Header in Files.Find($"{Place}/Public", ".h"))
        {
            Headers[Header[($"{Place}/Public".Length + 1)..]] = Unit;
        }
    }

    void Add(Unit Unit)
    {
        if (!Known.TryAdd(Unit.Name, Unit))
        {
            throw new BuildException($"There are two modules with the name '{Unit.Name}': {Known[Unit.Name].Directory} and {Unit.Directory}");
        }

        // Each shader's headers are named for its file alone, so two modules cannot share a name
        foreach (string Shader in Unit.Shaders)
        {
            string Name = Path.GetFileNameWithoutExtension(Shader);
            Unit? Other = Known.Values.FirstOrDefault(Each => Each != Unit && Each.Shaders.Any(Their => Path.GetFileNameWithoutExtension(Their) == Name));
            if (Other != null)
            {
                throw new BuildException($"{Unit.Name} and {Other.Name} both have a shader named {Name}.slang; rename one of them.");
            }
        }
        Units.Add(Unit);
    }

    /** Finds what Unit uses by name, and which of it its own users see too */
    void Resolve(Unit Unit, Rule Rule)
    {
        Unit.System.AddRange(RuleLoader.Get<string[]>(Rule, "System", []));
        foreach (string Name in RuleLoader.Get<string[]>(Rule, "Dependencies", []))
        {
            if (!Known.TryGetValue(Name, out Unit? Used))
            {
                throw new BuildException($"{Unit.Name} uses '{Name}', which does not exist. {Names.Suggest(Name, Known.Keys)}");
            }
            if (Used.Kind == UnitKind.EditorModule && Unit.Kind is not UnitKind.EditorModule)
            {
                throw new BuildException($"{Unit.Name} uses '{Name}', which only editors have. Make it 'class {Unit.Name} : EditorModule', or move what it needs.");
            }
            Unit.Dependencies.Add(Used);
        }
        if (Unit.IsLibrary)
        {
            return;
        }
        HashSet<Unit> Seen = [];
        foreach (string Header in Files.Find($"{Unit.Directory}/Public", ".h"))
        {
            Seen.UnionWith(GetIncludes(Header).Select(Each => FindOwner(Each, Unit)).OfType<Unit>());
        }
        Unit.Shown.AddRange(Unit.Dependencies.Where(Seen.Contains));
    }

    /** Adds to Wrong each module whose header a file of Unit includes and Unit does not name */
    void CheckIncludes(Unit Unit, List<string> Wrong)
    {
        List<Unit> Seen = Unit.GetSeen(), Said = [];
        foreach (string Name in Files.Find($"{Unit.Directory}/Public", ".h").Concat(Files.Find($"{Unit.Directory}/Private", ".h", ".cpp")))
        {
            foreach (string Include in GetIncludes(Name))
            {
                Unit? Owner = Headers.GetValueOrDefault(Include);
                if (Owner != null && Owner != Unit && !Seen.Contains(Owner) && !Said.Contains(Owner) && !Unit.PrivateInclude.Any(Place => File.Exists($"{Place}/{Include}")))
                {
                    Said.Add(Owner);
                    Wrong.Add($"{Name} includes \"{Include}\" of {Owner.Name}. Add \"{Owner.Name}\" to the Dependencies of {Unit.Name}.");
                }
            }
        }
    }

    /** Adds the tests program of Module when it has a Tests folder */
    void AddTests(Unit Module)
    {
        List<string> Sources = Files.Find($"{Module.Directory}/Tests", ".cpp");
        if (Sources.Count == 0)
        {
            return;
        }
        Unit Tests = new($"{Module.Name}Tests", UnitKind.Tests, Module.Directory, this);
        Tests.Sources.AddRange(Sources);
        Tests.Dependencies.Add(Module);
        Tests.Dependencies.Add(Known["Doctest"]);
        Tests.Dependencies.AddRange(Module.Dependencies);
        foreach (string Name in Files.Find($"{Module.Directory}/Tests", ".cpp", ".h"))
        {
            Tests.Dependencies.AddRange(GetIncludes(Name).Select(Each => FindOwner(Each, Module)).OfType<Unit>());
        }
        Tests.Dependencies = [.. Tests.Dependencies.Distinct()];
        Tests.PrivateInclude.Add($"{Module.Directory}/Tests");
        Tests.PrivateInclude.AddRange(Module.PrivateInclude.Where(Each => Each.StartsWith($"{Module.Directory}/Private")));
        Tests.PrivateDefines.Add($"ENGINE_DIRECTORY=\"{Engine.Folder}\"");
        Units.Add(Tests);
    }

    /** The module or library that the header Include belongs to */
    Unit? FindOwner(string Include, Unit Asking)
    {
        if (Headers.TryGetValue(Include, out Unit? Owner))
        {
            return Owner == Asking ? null : Owner;
        }
        Owner = Known.Values.FirstOrDefault(Each => Each.IsLibrary && Each.Include.Any(Place => File.Exists($"{Place}/{Include}")));
        Headers[Include] = Owner!;
        return Owner;
    }

    List<string> GetIncludes(string Name)
    {
        if (!Includes.TryGetValue(Name, out List<string>? Found))
        {
            Found = [.. IncludeLine().Matches(File.ReadAllText(Name)).Select(Each => Each.Groups[1].Value)];
            Includes[Name] = Found;
        }
        return Found;
    }

    [GeneratedRegex("""^[ \t]*#[ \t]*include[ \t]*["<]([^">]+)[">]""", RegexOptions.Multiline)]
    private static partial Regex IncludeLine();
}
