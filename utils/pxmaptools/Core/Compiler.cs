// Copyright (C) 2026 PrimeXT contributors
// SPDX-License-Identifier: GPL-3.0-or-later

using System.Diagnostics;
using System.Text;

namespace PxMapTools;

/// <summary>Finds and runs the map compilers.</summary>
public static class Compiler
{
	/// <summary>Folder of the map compilers: next to a staged game, else in the build folder.</summary>
	public static string? FindCompilers(string gameDir)
	{
		string compiler = OperatingSystem.IsWindows() ? "pxcsg.exe" : "pxcsg";
		for (var folder = new DirectoryInfo(gameDir); folder != null; folder = folder.Parent)
			foreach (string candidate in new[] { "sdk", "devkit", "sdk/devkit", "build/RelWithDebInfo/fusionxt/devkit", "build/Debug/fusionxt/devkit" })
			{
				string path = Path.Combine(folder.FullName, candidate);
				if (File.Exists(Path.Combine(path, compiler)))
					return path;
			}
		return null;
	}

	/// <summary>Runs pxcsg, pxbsp, pxvis and pxrad on a map in the maps folder of the game.</summary>
	public static async Task<bool> Compile(string compilers, string map, Action<string> report)
	{
		string stem = Path.ChangeExtension(map, null);
		var log = new StringBuilder();
		foreach (string tool in new[] { "pxcsg", "pxbsp", "pxvis", "pxrad" })
		{
			report($"compiling: {tool} …");
			var start = new ProcessStartInfo(Path.Combine(compilers, tool)) { RedirectStandardOutput = true, RedirectStandardError = true, WorkingDirectory = Path.GetDirectoryName(map)! };
			if (tool == "pxcsg")
			{
				start.ArgumentList.Add("-format");
				start.ArgumentList.Add("pxwm");
			}
			start.ArgumentList.Add(stem);
			using var process = Process.Start(start) ?? throw new IOException($"{tool} can't be started");
			var output = process.StandardOutput.ReadToEndAsync();
			var errors = process.StandardError.ReadToEndAsync();
			await process.WaitForExitAsync();
			log.Append(await output).Append(await errors);
			File.WriteAllText(stem + ".compile.log", log.ToString());
			if (process.ExitCode != 0)
			{
				report($"{tool} failed, see {stem}.compile.log");
				return false;
			}
		}
		report($"compiled {stem}.pxwm");
		return true;
	}
}
