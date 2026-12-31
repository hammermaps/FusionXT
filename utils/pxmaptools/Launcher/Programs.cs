using System.Diagnostics;
using System.Text.Json;

namespace PxLauncher;

public sealed record Program_(string Name, string Path, string Description, string[]? Arguments);
public sealed record Group(string Title, Program_[] Programs);
public sealed record Game(string Path, string[] Arguments, string Maps);
public sealed record ProgramList(Game Game, Group[] Groups)
{
	// the file next to the launcher replaces the built-in list
	public static ProgramList Load(string root)
	{
		string file = Path.Combine(root, "launcher.json");
		using Stream stream = File.Exists(file)
			? File.OpenRead(file)
			: typeof(ProgramList).Assembly.GetManifestResourceStream("programs.json")!;
		var options = new JsonSerializerOptions { PropertyNameCaseInsensitive = true, ReadCommentHandling = JsonCommentHandling.Skip };
		return JsonSerializer.Deserialize<ProgramList>(stream, options) ?? throw new InvalidDataException("empty program list");
	}
}

public static class Launching
{
	// the staged game folder: the first one upwards which has the game starter
	public static string FindRoot(string starter)
	{
		foreach (string start in new[] { AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
			for (var folder = new DirectoryInfo(start); folder != null; folder = folder.Parent)
				foreach (string candidate in new[] { folder.FullName, Path.Combine(folder.FullName, "mod") })
					if (Resolve(candidate, starter) != null)
						return candidate;
		return AppContext.BaseDirectory;
	}

	public static string? Resolve(string root, string path)
	{
		string full = Path.GetFullPath(Path.Combine(root, path));
		string[] names = OperatingSystem.IsWindows() ? [full + ".exe", full + ".cmd"] : [full];
		return names.FirstOrDefault(File.Exists);
	}

	public static void Start(string root, string file, IEnumerable<string> arguments, bool game)
	{
		var info = new ProcessStartInfo(file)
		{
			// the game expects its own folder, a tool its own
			WorkingDirectory = game ? root : Path.GetDirectoryName(file)!,
			UseShellExecute = false
		};
		foreach (string argument in arguments)
			info.ArgumentList.Add(argument);
		if (game && !OperatingSystem.IsWindows())
		{
			string? libraries = Environment.GetEnvironmentVariable("LD_LIBRARY_PATH");
			info.Environment["LD_LIBRARY_PATH"] = string.IsNullOrEmpty(libraries) ? root : root + ":" + libraries;
		}
		Process.Start(info)?.Dispose();
	}

	public static List<string> Maps(string root, string folder)
	{
		string full = Path.Combine(root, folder);
		if (!Directory.Exists(full))
			return [];
		return Directory.EnumerateFiles(full)
			.Where(f => f.EndsWith(".bsp", StringComparison.OrdinalIgnoreCase) || f.EndsWith(".pxwm", StringComparison.OrdinalIgnoreCase))
			.Select(f => Path.GetFileNameWithoutExtension(f))
			.Distinct().Order(StringComparer.OrdinalIgnoreCase).ToList();
	}

	public static List<string> GameArguments(Game game, string? map, bool window, bool coop, bool developer)
	{
		List<string> arguments = [.. game.Arguments];
		if (window)
			arguments.AddRange(["-windowed", "-width", "1280", "-height", "720"]);
		else
			arguments.Add("-fullscreen");
		if (developer)
			arguments.AddRange(["-dev", "1", "-log"]);
		if (coop)
			arguments.AddRange(["+maxplayers", "4", "+coop", "1"]);
		if (map != null)
			arguments.AddRange(["+map", map]);
		return arguments;
	}
}
