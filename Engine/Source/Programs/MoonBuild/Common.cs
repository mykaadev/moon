using System.Text;
using System.Text.RegularExpressions;

namespace MoonBuild;

// Stops the build with a message for people, without a trace of the code
class BuildException(string Message) : Exception(Message);

// Files and folders, with forward slashes, which every tool of the build understands
static class Files
{
    /** Path as a full path with forward slashes */
    public static string Full(params string[] Parts) => Path.GetFullPath(Path.Combine(Parts)).Replace('\\', '/').TrimEnd('/');

    /** The files under Folder whose name ends with one of Endings, sorted */
    public static List<string> Find(string Folder, params string[] Endings)
    {
        if (!Directory.Exists(Folder))
        {
            return [];
        }
        List<string> Found = [.. Directory.EnumerateFiles(Folder, "*", SearchOption.AllDirectories)
            .Select(Each => Each.Replace('\\', '/'))
            .Where(Each => Endings.Length == 0 || Endings.Any(End => Each.EndsWith(End, StringComparison.OrdinalIgnoreCase)))];
        Found.Sort(StringComparer.Ordinal);
        return Found;
    }

    /** Writes Text to Name only when it differs; true when it did */
    public static bool WriteIfChanged(string Name, string Text)
    {
        if (File.Exists(Name) && File.ReadAllText(Name) == Text)
        {
            return false;
        }
        Directory.CreateDirectory(Path.GetDirectoryName(Name)!);
        File.WriteAllText(Name, Text, new UTF8Encoding(false));
        return true;
    }

    /** Copies From over To, unless To is the same already */
    public static void Copy(string From, string To)
    {
        FileInfo Old = new(To), New = new(From);
        if (!Old.Exists || Old.Length != New.Length || Old.LastWriteTimeUtc != New.LastWriteTimeUtc)
        {
            Directory.CreateDirectory(Path.GetDirectoryName(To)!);
            File.Copy(From, To, true);
        }
    }

    /** Makes the folder To hold the same files as From but not those in Skipped, and no others */
    public static void Mirror(string From, string To, HashSet<string>? Skipped = null)
    {
        List<string> Wanted = [.. Find(From).Where(Each => Skipped == null || !Skipped.Contains(Each))];
        HashSet<string> Kept = [.. Wanted.Select(Each => To + Each[From.Length..])];

        // Windows takes rock.asset and Rock.asset for one file, so an old name goes before the new one comes
        foreach (string Name in Find(To).Where(Each => !Kept.Contains(Each)))
        {
            File.Delete(Name);
        }
        foreach (string Name in Wanted)
        {
            Copy(Name, To + Name[From.Length..]);
        }
    }

    /** True when Name, a path inside a folder, fits Pattern */
    public static bool Fits(string Name, string Pattern)
    {
        string Text = Regex.Escape(Pattern).Replace(@"\*\*/", "(.*/)?").Replace(@"\*", "[^/]*");
        return Regex.IsMatch(Name, $"^{Text}$");
    }
}

// Help with wrong names
static class Names
{
    /** "Did you mean X?" with the nearest of Known, or the empty text when none is near */
    public static string Suggest(string Name, IEnumerable<string> Known)
    {
        string? Best = Known.MinBy(Each => GetDistance(Name.ToLowerInvariant(), Each.ToLowerInvariant()));
        return Best != null && GetDistance(Name.ToLowerInvariant(), Best.ToLowerInvariant()) <= Math.Max(2, Name.Length / 3) ? $"Did you mean '{Best}'?" : "";
    }

    /** How many letters one must change, add or take away to get from A to B */
    static int GetDistance(string A, string B)
    {
        int[] Row = [.. Enumerable.Range(0, B.Length + 1)];
        for (int I = 1; I <= A.Length; ++I)
        {
            int Corner = Row[0]++;
            for (int J = 1; J <= B.Length; ++J)
            {
                int Above = Row[J];
                Row[J] = Math.Min(Math.Min(Above, Row[J - 1]) + 1, Corner + (A[I - 1] == B[J - 1] ? 0 : 1));
                Corner = Above;
            }
        }
        return Row[^1];
    }
}
