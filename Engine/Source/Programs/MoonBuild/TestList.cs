using System.Text.RegularExpressions;

namespace MoonBuild;

// Finds the tests of a tree and runs them
static partial class TestList
{
    /** A check of the code or of the build that is no program. Run gives what is wrong, or null */
    record Check(string Name, Func<string?> Run);

    static List<Check> GetChecks(SourceTree Tree)
    {
        List<Check> Checks = [];
        if (Tree.ProjectName == null)
        {
            Checks.Add(new Check("Engine.Initializers", () => CheckInitializers(Tree)));
            Checks.Add(new Check("Engine.Names", () => CheckNames(Tree)));
        }
        if (Tree.Units.Any(Each => Each.Shaders.Count > 0))
        {
            Checks.Add(new Check($"{Tree.ProjectName ?? "Engine"}.ShaderHeaders", () => CheckShaderHeaders(Tree)));
        }
        return Checks;
    }

    /** The engine makes no value with braces */
    static string? CheckInitializers(SourceTree Tree)
    {
        List<string> Wrong = SourceCheck.Run(Tree.Folder);
        return Wrong.Count == 0 ? null : "Make these values with a constructor, or a variable that is written to:\n" + string.Join("\n", Wrong);
    }

    /** Each type of the engine has the letter, the ending and the folder of its kind */
    static string? CheckNames(SourceTree Tree)
    {
        List<string> Wrong = NameCheck.Run(Tree.Folder);
        return Wrong.Count == 0 ? null : string.Join("\n", Wrong);
    }

    /** Ninja knows the headers of shaders that the code was compiled with, so a changed shader compiles that code again */
    static string? CheckShaderHeaders(SourceTree Tree)
    {
        List<string> Objects = [.. Tree.Units.Where(Each => Each.Shaders.Count > 0).SelectMany(Unit => Unit.Sources
            .Where(Each => ShaderInclude().IsMatch(File.ReadAllText(Each))).Select(Each => NinjaFile.GetObject(Unit, Each)))];
        if (Objects.Count == 0)
        {
            return null;
        }

        // An object's line, then a line for each file it was made from, after spaces
        HashSet<string> Good = [];
        List<string> Wrong = [];
        string Object = "";
        int Ended = Toolchain.Run("ninja", ["-C", Tree.BuildFolder, "-t", "deps", .. Objects], Tree.Folder, Line =>
        {
            string File = Line.Trim();
            if (!Line.StartsWith(' '))
            {
                Object = Line.Split(": #deps")[0];
            }
            else if (File.StartsWith($"{NinjaFile.ShaderHeaders}/"))
            {
                Good.Add(Object);
            }
            else if (File.Contains($"/{NinjaFile.ShaderHeaders}/"))
            {
                Wrong.Add($"{Object} was made with {File}, a name that Ninja does not know the header by.");
            }
        });
        if (Ended != 0)
        {
            return $"Ninja ended with {Ended}.";
        }
        Wrong.AddRange(Objects.Where(Each => !Good.Contains(Each)).Select(Each => $"{Each} does not wait for the shader that it includes."));
        return Wrong.Count == 0 ? null : string.Join("\n", Wrong);
    }

    /** Writes the name of each test of Tree, as the Tests panel of the editor reads it */
    public static void Print(SourceTree Tree)
    {
        foreach (string Name in GetNames(Tree, Find(Tree)))
        {
            Console.WriteLine($"Test: {Name}");
        }
    }

    static List<string> GetNames(SourceTree Tree, List<Test> Tests) => [.. GetChecks(Tree).Select(Each => Each.Name), .. Tests.Select(Each => Each.Name)];

    /** The names that Filter asks for: names after commas, or parts of names */
    static HashSet<string> Choose(List<string> Names, string Filter)
    {
        HashSet<string> Chosen = [];
        foreach (string Part in Filter.Split(',', StringSplitOptions.TrimEntries))
        {
            Chosen.UnionWith(Names.Contains(Part) ? [Part] : Names.Where(Each => Each.Contains(Part, StringComparison.OrdinalIgnoreCase)));
        }
        return Chosen;
    }

    /** Runs the tests of Tree that Filter asks for, all for an empty one. True when all are good */
    public static bool Run(SourceTree Tree, string Filter)
    {
        List<Test> All = Find(Tree);
        HashSet<string> Chosen = Choose(GetNames(Tree, All), Filter);
        List<Test> Tests = [.. All.Where(Each => Chosen.Contains(Each.Name))];
        List<string> Failed = [];
        int Done = 0;
        List<Check> Checks = [.. GetChecks(Tree).Where(Each => Chosen.Contains(Each.Name))];
        int Count = Tests.Count + Checks.Count;
        void Show(string Name, string? Wrong, TimeSpan Took)
        {
            lock (Failed)
            {
                Console.WriteLine($"[{++Done}/{Count}] {(Wrong == null ? "good  " : "FAILED")} {Name} ({Took.TotalSeconds:0.0} s)");
                if (Wrong != null)
                {
                    Failed.Add(Name);
                    Console.WriteLine(Wrong);
                }
            }
        }
        void RunOne(string Name, Func<string?> Run)
        {
            long Start = System.Diagnostics.Stopwatch.GetTimestamp();
            string? Wrong = Run();
            Show(Name, Wrong, System.Diagnostics.Stopwatch.GetElapsedTime(Start));
        }

        foreach (Check Each in Checks)
        {
            RunOne(Each.Name, Each.Run);
        }
        Parallel.ForEach(Tests.Where(Each => Each.IsQuick), Each => RunOne(Each.Name, Each.Run));
        foreach (Test Each in Tests.Where(Each => !Each.IsQuick))
        {
            RunOne(Each.Name, Each.Run);
        }
        Console.WriteLine(Failed.Count == 0 ? $"All {Count} tests are good." : $"{Failed.Count} of {Count} tests failed: {string.Join(", ", Failed)}");
        return Failed.Count == 0;
    }

    static List<Test> Find(SourceTree Tree)
    {
        List<Test> Tests = [.. Tree.Units.Where(Each => Each.Kind == UnitKind.Tests).Select(Each => new Test(Each.Name, NinjaFile.GetProgram(Each), []))];
        if (Tree.ProjectName == null)
        {
            AddEngineTests(Tree, Tests);
        }
        else
        {
            AddProjectTests(Tree, Tests);
        }
        return Tests;
    }

    static void AddEngineTests(SourceTree Tree, List<Test> Tests)
    {
        // The Insights viewer needs the profiler, which a Shipping build has not
        bool bShipping = Tree.Configuration == Configuration.Shipping;
        foreach (Unit Each in Tree.Units.Where(Each => Each.Kind == UnitKind.Program && Directory.Exists($"{Each.Directory}/Private") && !(bShipping && Each.Name == "Insights")))
        {
            Tests.Add(new Test($"{Each.Name}.Smoke", NinjaFile.GetProgram(Each), ["-ExitAfterFrames=10", "-NoSettings"], "dummy"));
        }

        // The Launcher makes a project of each template, and the game plays it for a second
        string Programs = NinjaFile.GetProgramFolder(Tree);
        string Made = $"{Tree.BuildFolder}/TemplateProjects";
        foreach (string File in Directory.GetFiles($"{Tree.Folder}/Templates", "Template.toml", SearchOption.AllDirectories).Order())
        {
            string Name = Path.GetFileName(Path.GetDirectoryName(File)!);
            string Title = TemplateName().Match(System.IO.File.ReadAllText(File)).Groups[1].Value;
            Tests.Add(new Test($"Templates.{Name}.Make", $"{Programs}/Launcher.exe", [$"-NewProject={Name}", $"-Location={Made}/{Name}", $"-Template={Title}"],
                "dummy", $"{Made}/{Name}"));
            Tests.Add(new Test($"Templates.{Name}.Play", $"{Programs}/{Programs_Game}.exe", [$"-Project={Made}/{Name}/{Name}/{Name}.project", "-ExitAfterFrames=60"],
                "dummy", null, Text => Complaint().IsMatch(Text) ? "A new project must start without a warning." : null));
        }
    }

    static void AddProjectTests(SourceTree Tree, List<Test> Tests)
    {
        string Name = Tree.ProjectName!;
        string Programs = NinjaFile.GetProgramFolder(Tree);
        string Output = $"{Tree.BuildFolder}/Tests";
        string Game = $"{Programs}/{Name}.exe", Editor = $"{Programs}/{Name}Editor.exe";
        Tests.Add(new Test($"{Name}Game.Smoke", Game, ["-ExitAfterFrames=10"], "dummy"));
        List<string> Started = [.. Tree.GetModules(false).Where(Generated.HasStartupCode).Select(Each => Each.Name)];
        Tests.Add(new Test($"{Name}Game.Modules", Game, ["-ExitAfterFrames=1"], "dummy", null, Text =>
        {
            string Line = Text.Split('\n').FirstOrDefault(Each => Each.Contains("Registered the modules:")) ?? "";
            string? Missing = Started.FirstOrDefault(Each => !Regex.IsMatch(Line, $"[ ,]{Each}[,.]"));
            return Missing == null ? null : $"The game does not start its module {Missing}.";
        }));
        Tests.Add(new Test($"{Name}Game.Benchmark", Game, ["-Benchmark=1", "-assets.ReadCooked=false", $"-BenchmarkReport={Output}/Benchmark/Benchmark.toml"],
            "dummy", $"{Output}/Benchmark"));

        // Meshes that are not cooked are cut each time they load, so they are cooked once before the first picture
        string Cli = $"{Programs}/{Name}CLI.exe";
        Lazy<string?> Cooked = new(() => File.Exists(Cli) ? new Test($"{Name}CLI.Cook", Cli, ["asset.cook"]).Run() : null);

        // Each Tests/Golden/<Test>.toml draws a scene and compares it with <Test>.png beside it
        foreach (string Golden in Files.Find($"{Tree.Folder}/Tests/Golden", ".toml"))
        {
            // A Shipping game has no console and takes no test options
            if (Tree.Configuration == Configuration.Shipping && NeedsDeveloper().IsMatch(File.ReadAllText(Golden)))
            {
                continue;
            }
            Tests.Add(new Test($"{Name}Game.Golden.{Path.GetFileNameWithoutExtension(Golden)}", Game, [$"-Golden={Golden}", $"-GoldenOutput={Output}/Golden"],
                "offscreen", null, null, Cooked));
        }
        if (Tree.Configuration == Configuration.Shipping)
        {
            return;
        }
        Tests.Add(new Test($"{Name}Editor.Smoke", Editor, ["-ExitAfterFrames=10"], "dummy"));

        // Each Tests/Editor/<Test>.commands drives the hidden editor, whose report must match
        foreach (string File in Files.Find($"{Tree.Folder}/Tests/Editor", ".commands"))
        {
            string Script = Path.GetFileNameWithoutExtension(File);
            string Report = $"{Output}/Editor/{Script}/Report.json";
            string Baseline = $"{Tree.Folder}/Tests/Editor/Baselines/{Script}.json";
            Tests.Add(new Test($"{Name}Editor.Script.{Script}", Editor, [$"-RunFile={File}", $"-RunReport={Report}"], "offscreen", $"{Output}/Editor/{Script}",
                _ => Test.CompareReport(Report, Baseline), Cooked));
        }
        Tests.Add(new Test($"{Name}CLI.Smoke", Cli, ["help", "entity.list"]));
    }

    const string Programs_Game = "MoonGame";

    [GeneratedRegex(@"^[ \t]*#[ \t]*include[ \t]*""Shaders/[^""]+\.(spv|layout)\.h""", RegexOptions.Multiline)]
    private static partial Regex ShaderInclude();

    [GeneratedRegex("^Name = \"(.*)\"", RegexOptions.Multiline)]
    private static partial Regex TemplateName();

    [GeneratedRegex("(Warning|Error): ")]
    private static partial Regex Complaint();

    [GeneratedRegex(@"^(Exec\s*=|Arguments\s*=|NeedsConsole\s*=\s*true)", RegexOptions.Multiline)]
    private static partial Regex NeedsDeveloper();
}
