using System.Diagnostics;
using System.Text;

namespace MoonBuild;

// Builds the engine, or a game project that uses it
static class MoonBuild
{
    /** Asks Build.bat to make the tool again, as its own code changed */
    const int IsOld = 99;

    static string? ProjectFolder;
    static string Target = "";
    static string Only = "";
    static bool bTest, bRun, bShare, bClean, bFiles, bList;
    static Configuration Chosen = Configuration.Development;

    /** The longest engine folder whose deepest build files stay under the 260 letters of Windows */
    const int MaxEngineFolder = 70;

    static int Main(string[] Arguments)
    {
        WriteUtf8();
        try
        {
            if (Arguments is ["embed", string Name, string Spirv, string Reflection])
            {
                Shaders.Embed(Name, Spirv, Reflection);
                return 0;
            }
            string EngineFolder = Files.Full(AppContext.BaseDirectory, "../..");
            if (Files.Find($"{EngineFolder}/Source/Programs/MoonBuild", ".cs", ".csproj").Any(Each => File.GetLastWriteTimeUtc(Each) > File.GetLastWriteTimeUtc(typeof(MoonBuild).Assembly.Location)))
            {
                return IsOld;
            }
            if (Arguments is ["check"])
            {
                Toolchain.PrepareNinja(EngineFolder);
                List<string> Wrong = ToolCheck.Run();
                Wrong.ForEach(Console.Error.WriteLine);
                return Wrong.Count == 0 ? 0 : 1;
            }
            Read(Arguments);

            // Windows refuses paths over 260 letters, and the deepest build files sit 175 below the engine
            if (EngineFolder.Length > MaxEngineFolder)
            {
                Console.Error.WriteLine($"Warning: the engine's folder is {EngineFolder.Length} letters long, and some build files will fail. "
                    + $"Move moon to a folder of at most {MaxEngineFolder} letters, such as C:\\moon.");
            }
            return Build(EngineFolder) ? 0 : 1;
        }
        catch (BuildException Error)
        {
            Console.Error.WriteLine(Error.Message);
            return 1;
        }
    }

    /** Makes a program that reads what the build writes, such as the editor, get UTF-8 and not the code page of the computer */
    static void WriteUtf8()
    {
        static StreamWriter Open(Stream Output) => new(Output, new UTF8Encoding(false)) { AutoFlush = true };
        if (Console.IsOutputRedirected)
        {
            Console.SetOut(Open(Console.OpenStandardOutput()));
        }
        if (Console.IsErrorRedirected)
        {
            Console.SetError(Open(Console.OpenStandardError()));
        }
    }

    static void Read(string[] Arguments)
    {
        string[] Known = [.. Enum.GetNames<Configuration>(), "--project", "--target", "--test", "--list", "--only", "--run", "--share", "--clean", "--files"];
        for (int Index = 0; Index < Arguments.Length; ++Index)
        {
            string Argument = Arguments[Index];
            string Next() => ++Index < Arguments.Length ? Arguments[Index] : throw new BuildException($"{Argument} needs a value after it.");
            switch (Argument.ToLowerInvariant())
            {
                case "--project":
                    string Given = Next();
                    ProjectFolder = Files.Full(Given.EndsWith(".project", StringComparison.OrdinalIgnoreCase) ? Path.GetDirectoryName(Path.GetFullPath(Given))! : Given);
                    break;
                case "--target":
                    Target = Next();
                    break;
                case "--only":
                    Only = Next();
                    bTest = true;
                    break;
                case "--test":
                    bTest = true;
                    break;
                case "--list":
                    bList = true;
                    break;
                case "--run":
                    bRun = true;
                    break;
                case "--share":
                    bShare = true;
                    break;
                case "--clean":
                    bClean = true;
                    break;
                case "--files":
                    bFiles = true;
                    break;
                default:
                    if (!Enum.TryParse(Argument, true, out Chosen) || !Enum.IsDefined(Chosen))
                    {
                        throw new BuildException($"There is no option '{Argument}'. {Names.Suggest(Argument, Known)}\nThe options: {string.Join(" ", Known)}");
                    }
                    break;
            }
        }
    }

    static bool Build(string EngineFolder)
    {
        if (bShare)
        {
            // A friend gets the game for players, and nothing else has to be built for it
            string Name = Path.GetFileNameWithoutExtension(SourceTree.FindProjectFile(ProjectFolder ?? throw new BuildException("--share needs --project with the folder of the game.")));
            Chosen = Configuration.Shipping;
            Target = $"{Name}Game";
            Shared.BeginStep("Build");
        }
        long Start = Stopwatch.GetTimestamp();
        string Version = File.ReadAllText($"{EngineFolder}/Version.txt").Trim();

        // Two builds at once would write the same files
        using FileStream Lock = WaitForOthers($"{EngineFolder}/Intermediate/Build.lock");
        if (bClean)
        {
            Clean(ProjectFolder ?? EngineFolder);
        }
        Toolchain.PrepareNinja(EngineFolder);
        SourceTree Engine = new(EngineFolder, null, Chosen);
        Programs.Add(Engine);
        NinjaFile.Write(Engine, Version);
        SourceTree Tree = Engine;
        if (ProjectFolder != null)
        {
            if (!SourceTree.HasCode(ProjectFolder))
            {
                if (bList)
                {
                    return true;
                }
                return BuildReady(Engine, Path.GetFileNameWithoutExtension(SourceTree.FindProjectFile(ProjectFolder)), Lock);
            }
            Tree = new(ProjectFolder, Engine, Chosen);
            Programs.Add(Tree);
            NinjaFile.Write(Tree, Version);
        }
        Solution.Write(Tree);
        if (bList)
        {
            TestList.Print(Tree);
            return true;
        }
        if (bFiles)
        {
            Console.WriteLine($"Wrote the solution of {Tree.ProjectName ?? "the engine"}.");
            return true;
        }

        string Started = Tree.ProjectName != null ? $"{Tree.ProjectName}Game" : "Launcher";
        if (bRun && !bTest && Target == "" && Tree != Engine)
        {
            Target = Started;
        }

        // Tests take as long to build as the rest, so only --test asks for them
        bool IsForTests(Unit Each) => Each.Kind == UnitKind.Tests || Each.Name.StartsWith(Templates.ModuleName);
        List<Unit> Wanted = [.. Tree.Units.Where(Each => Each.IsProgram && (Target == "" ? bTest || !IsForTests(Each) : Each.Name == Target))];
        if (Wanted.Count == 0)
        {
            throw new BuildException($"There is no program '{Target}'. {Names.Suggest(Target, Tree.Units.Where(Each => Each.IsProgram).Select(Each => Each.Name))}");
        }
        if (Tree != Engine)
        {
            // The engine is built once for all projects: only the parts this one uses
            IEnumerable<string> Parts = Wanted.SelectMany(Each => Each.GetLinked()).Distinct().Where(Each => Each.Tree == Engine && Each.Sources.Count > 0).Select(NinjaFile.GetArchive);
            if (!RunNinja(Engine, Parts))
            {
                return false;
            }
        }
        if (!RunNinja(Tree, Wanted.Select(Each => Each.Name)))
        {
            return false;
        }
        Programs.Ship(Tree);
        Console.WriteLine($"Built {Tree.ProjectName ?? "the engine"} ({Chosen}) in {Stopwatch.GetElapsedTime(Start).TotalSeconds:0.0} s.");
        Lock.Dispose();
        if (bShare)
        {
            Shared.EndStep($"Built in {Stopwatch.GetElapsedTime(Start).TotalSeconds:0} s");
            Shared.Make(Tree.Folder, Tree.ProjectName!);
        }
        if (bTest && !TestList.Run(Tree, Only))
        {
            return false;
        }
        return !bRun || Toolchain.Run(NinjaFile.GetProgram(Tree.Units.First(Each => Each.Name == Started)), [], Tree.Folder) == 0;
    }

    /** Builds the programs that open a project without C++, for the project Name, then lets other builds go on with Lock */
    static bool BuildReady(SourceTree Engine, string Name, FileStream Lock)
    {
        string[] Ready = [Programs.ReadyGame, Programs.ReadyEditor, Programs.ReadyCommandLine];
        string[] Own = [$"{Name}Game", $"{Name}Editor", $"{Name}CLI"];
        if (Target != "" && !Own.Contains(Target))
        {
            throw new BuildException($"There is no program '{Target}'. {Names.Suggest(Target, Own)}");
        }
        IEnumerable<string> Wanted = Ready.Where((Each, Index) => (Target == "" || Own[Index] == Target) && Engine.Units.Any(Unit => Unit.Name == Each));
        if (!RunNinja(Engine, Wanted))
        {
            return false;
        }
        Programs.Ship(Engine);
        string Game = $"{NinjaFile.GetProgramFolder(Engine)}/{Programs.ReadyGame}.exe";
        if (Chosen == Configuration.Shipping)
        {
            Game = Programs.ShipReady(Engine, ProjectFolder!, Name);
        }
        Lock.Dispose();
        if (bShare)
        {
            Shared.EndStep("The ready-made game, as there is no C++");
            Shared.Make(ProjectFolder!, Name);
            return true;
        }
        Console.WriteLine($"{Name} has no C++ of its own, so the engine's programs open it.");
        return !bRun || Toolchain.Run(Game, [$"-Project={ProjectFolder}/{Name}.project"], ProjectFolder!) == 0;
    }

    static bool RunNinja(SourceTree Tree, IEnumerable<string> Targets) => Toolchain.Run("ninja", ["-C", Tree.BuildFolder, .. Targets], Tree.Folder) == 0;

    static void Clean(string Folder)
    {
        foreach (string Each in new[] { $"{Folder}/Intermediate/Build/{Chosen}", $"{Folder}/Binaries/{Chosen}" }.Where(Directory.Exists))
        {
            Directory.Delete(Each, true);
        }
    }

    static FileStream WaitForOthers(string Name)
    {
        Directory.CreateDirectory(Path.GetDirectoryName(Name)!);
        for (bool bSaid = false;; Thread.Sleep(200))
        {
            try
            {
                return new FileStream(Name, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);
            }
            catch (IOException)
            {
                if (!bSaid)
                {
                    Console.WriteLine("Waiting for another build to end...");
                    bSaid = true;
                }
            }
        }
    }
}
