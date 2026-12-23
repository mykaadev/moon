using System.Diagnostics;

namespace MoonBuild;

// Checks of the build tool itself, which the tests of ProjectBuild start
static class ToolCheck
{
    /** What is wrong with the tool, tried in a folder that goes again */
    public static List<string> Run()
    {
        string Folder = Files.Full(Path.GetTempPath(), $"Moon Build {Guid.NewGuid()}");
        Directory.CreateDirectory(Folder);
        try
        {
            return [.. CheckReplace(Folder), .. CheckMirror(Folder)];
        }
        finally
        {
            Directory.Delete(Folder, true);
        }
    }

    /** A program is made again each time, also while the ones of earlier builds run */
    static List<string> CheckReplace(string Folder)
    {
        const int Builds = 3;
        string Shell = Environment.GetEnvironmentVariable("ComSpec")!;
        string Program = $"{Folder}/Racer.exe".Replace('/', '\\');
        string Command = NinjaFile.GetReplaceCommand($"\"{Program}\"", $"copy /y \"{Shell}\" \"{Program}\" >nul");
        List<Process> Running = [];
        List<string> Wrong = [];
        int Build()
        {
            using Process Started = Process.Start(new ProcessStartInfo(Shell, $"/d /c \"{Command}\""))!;
            Started.WaitForExit();
            return Started.ExitCode;
        }
        for (int Index = 1; Index <= Builds; ++Index)
        {
            int Ended = Build();
            if (Ended != 0)
            {
                Wrong.Add($"Build {Index} of a program that runs ended with {Ended}.");
                break;
            }

            // A shell runs until its input ends
            ProcessStartInfo Info = new(Program, "/d /q /k");
            Info.RedirectStandardInput = true;
            Info.RedirectStandardOutput = true;
            Running.Add(Process.Start(Info)!);
        }
        foreach (Process Each in Running)
        {
            Each.StandardInput.Close();
            Each.WaitForExit();
            Each.Dispose();
        }
        if (Wrong.Count == 0 && (Build() != 0 || Directory.GetFiles(Folder).Length != 1))
        {
            Wrong.Add("A build leaves older programs behind that no longer run.");
        }
        return Wrong;
    }

    /** A copied folder follows its original, also when only upper and lower case of a name change */
    static List<string> CheckMirror(string Folder)
    {
        string From = $"{Folder}/Content", To = $"{Folder}/Share/Content";
        List<string> Wrong = [];
        void Check(params string[] Expected)
        {
            Files.Mirror(From, To);
            string[] Found = [.. Files.Find(To).Select(Each => Each[(To.Length + 1)..])];

            // A folder that is there already keeps its name, which Windows reads as the same
            if (!Found.SequenceEqual(Expected, StringComparer.OrdinalIgnoreCase))
            {
                Wrong.Add($"The copy of a folder with {string.Join(", ", Expected)} has {(Found.Length == 0 ? "nothing" : string.Join(", ", Found))}.");
            }
        }
        Files.WriteIfChanged($"{From}/meshes/rock.asset", "Rock");
        Files.WriteIfChanged($"{From}/meshes/tree.asset", "Tree");
        Check("meshes/rock.asset", "meshes/tree.asset");
        File.Move($"{From}/meshes/rock.asset", $"{From}/meshes/Rock.asset");
        Check("meshes/Rock.asset", "meshes/tree.asset");
        Directory.Move($"{From}/meshes", $"{From}/Moved");
        Directory.Move($"{From}/Moved", $"{From}/Meshes");
        Check("Meshes/Rock.asset", "Meshes/tree.asset");
        File.Delete($"{From}/Meshes/tree.asset");
        Check("Meshes/Rock.asset");
        return Wrong;
    }
}
