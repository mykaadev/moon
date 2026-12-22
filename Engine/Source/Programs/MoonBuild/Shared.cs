using System.Diagnostics;
using System.IO.Compression;

namespace MoonBuild;

// Makes the folder and the zip that a player gets
static class Shared
{
    /** Says that the step Name of a share starts, as the editor's Zip Project window reads it */
    public static void BeginStep(string Name) => Console.WriteLine($"Share step: {Name}");

    /** Says how the step that runs went */
    public static void EndStep(string Result) => Console.WriteLine($"Share result: {Result}");

    /** Puts the Shipping game Name of Project in Binaries/Share, tests it, and zips it */
    public static void Make(string Project, string Name)
    {
        GameFacts Facts = new($"{Project}/{Name}.project");
        string Title = Facts.FileTitle, Built = $"{Project}/Binaries/{Configuration.Shipping}";
        string Place = $"{Project}/Binaries/Share", Folder = $"{Place}/{Title}", Program = $"{Folder}/{Title}.exe";

        // The older game goes first, so nobody sends it after a share that failed
        Directory.CreateDirectory(Folder);
        foreach (string Each in Directory.GetFiles(Place, "*.zip"))
        {
            File.Delete(Each);
        }
        foreach (string Each in Directory.GetDirectories(Place).Where(Each => Path.GetFileName(Each) != Title && File.Exists($"{Each}/{Name}.project")))
        {
            Directory.Delete(Each, true);
        }

        BeginStep("Pack");
        GameContent Content = new(Project);
        string SourceText = string.Concat(Files.Find($"{Project}/Source", ".cpp", ".h").Select(File.ReadAllText));
        HashSet<string> LeftOut = Content.FindLeftOut(Facts, SourceText, out int Scenes);
        Files.Copy($"{Built}/ThirdPartyNotices.txt", $"{Folder}/ThirdPartyNotices.txt");
        Files.Copy($"{Project}/{Name}.project", $"{Folder}/{Name}.project");
        Files.Mirror($"{Project}/Content", $"{Folder}/Content", LeftOut);
        Files.Mirror($"{Project}/Config", $"{Folder}/Config");
        Files.Mirror($"{Built}/{Generated.ShippedContent}", $"{Folder}/{Generated.ShippedContent}");

        string Whole = CookSelene(Project, Name, Folder);

        // Always a fresh copy, as the icon is written into it
        File.Copy($"{Built}/{Name}.exe", Program, true);
        string? Icon = Facts.Icon == "" ? null : Content.FindFile(Facts.Icon) ?? throw new BuildException("error: The icon of the game is missing. Choose another one in Settings, General.");
        ProgramStamp.Write(Program, Facts, Icon);
        List<string> All = Files.Find(Folder);
        string Without = Scenes == 0 ? "" : $", without {Scenes} {(Scenes == 1 ? "scene" : "scenes")}";
        EndStep($"{All.Count} files, {GetSize(All.Sum(Each => new FileInfo(Each).Length))}{Without}{Whole}");

        // Only a start from the copy shows that it needs nothing else of this computer
        BeginStep("Try");
        Test Trial = new("Share", Program, ["-ExitAfterFrames=30"], "dummy", null, FindError);
        if (Trial.Run() is string Wrong)
        {
            throw new BuildException($"{Wrong}\nThere is no zip, as the game does not work from its own folder.");
        }
        EndStep("It starts from its own folder");

        BeginStep("Zip");
        string Zip = $"{Place}/{Title} {Facts.Version}.zip".Replace(" .zip", ".zip");
        ZipFile.CreateFromDirectory(Folder, Zip, CompressionLevel.Optimal, true);
        EndStep($"{Path.GetFileName(Zip)}, {GetSize(new FileInfo(Zip).Length)}");
        Console.WriteLine($"Ready to share: {Zip}");
    }

    /**
     * Puts the clusters of the meshes with Selene on into the game in Folder, as a game cannot make them.
     * Gives what a player misses, or nothing
     */
    static string CookSelene(string Project, string Name, string Folder)
    {
        string Cooked = $"{Folder}/Intermediate/Cooked";
        if (Directory.Exists(Cooked))
        {
            Directory.Delete(Cooked, true);
        }
        if (!Files.Find($"{Project}/Content", ".asset").Any(IsCut))
        {
            return "";
        }

        // The tool of the project, or the one that opens every project: what was built last knows today's format
        string Engine = Files.Full(AppContext.BaseDirectory, "../..");
        string[] Tools = [$"{Project}/Binaries/{Configuration.Development}/{Name}CLI.exe", $"{Engine}/Binaries/{Configuration.Development}/{Programs.ReadyCommandLine}.exe"];
        string? Tool = Tools.Where(File.Exists).MaxBy(File.GetLastWriteTimeUtc);
        if (Tool == null)
        {
            return ". Meshes with Selene draw whole: build the project for Development, then share again";
        }
        ProcessStartInfo Info = new(Tool, [$"-Project={Project}/{Name}.project", "asset.cook --selene"]);
        Info.RedirectStandardOutput = true;
        Info.Environment["MOON_COOKED_DATA"] = Cooked;
        using Process Started = Process.Start(Info)!;
        string Text = Started.StandardOutput.ReadToEnd();
        Started.WaitForExit();
        return Started.ExitCode == 0 ? "" : throw new BuildException($"{Text}\nerror: The meshes with Selene cannot be prepared.");
    }

    /** True when the asset file at Name is a mesh, and its head does not turn Selene off */
    static bool IsCut(string Name)
    {
        using StreamReader Reader = new(Name, System.Text.Encoding.Latin1);
        bool bMesh = false, bSelene = true;
        while (Reader.ReadLine() is string Line && !Line.StartsWith("#~ data"))
        {
            bMesh |= Line.Replace(" ", "") == "Type=\"Mesh\"";
            bSelene &= Line.Replace(" ", "") != "bSelene=false";
        }
        return bMesh && bSelene;
    }

    static string GetSize(long Bytes) => FormattableString.Invariant($"{Bytes / 1048576.0:0.0} MB");

    /** The first error in a started game's text as the compiler writes one, or null */
    static string? FindError(string Text)
    {
        string? Line = Text.Split('\n').FirstOrDefault(Each => Each.Contains("Error: "));
        return Line == null ? null : $"error: {Line[(Line.IndexOf("Error: ") + "Error: ".Length)..]}";
    }
}
