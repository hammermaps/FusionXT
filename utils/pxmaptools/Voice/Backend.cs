using System.Diagnostics;
using System.Text.Json.Nodes;

namespace PxVoice;

public sealed record Voice(string Id, string Name, bool Available, bool Learned, string Sample)
{
	public override string ToString() => Learned ? $"{Name} (gelernt)" : Available ? Name : $"{Name} (keine Stimme vorhanden)";
}

/// <summary>The script does the work, its service keeps the speech model loaded.</summary>
public sealed class Backend : IDisposable
{
	readonly Runtime runtime;
	Process? service;

	public Backend(Runtime runtime) => this.runtime = runtime;

	public bool Running => service is { HasExited: false };

	public static string? FindRoot()
	{
		foreach (string start in new[] { Environment.GetEnvironmentVariable("FUSIONXT_ROOT") ?? "", AppContext.BaseDirectory, Directory.GetCurrentDirectory() })
			for (var folder = start.Length > 0 ? new DirectoryInfo(start) : null; folder != null; folder = folder.Parent)
				if (Directory.Exists(Path.Combine(folder.FullName, "mod", "fusionxt")))
					return folder.FullName;
		return null;
	}

	public List<Voice> Voices()
	{
		using var run = Process.Start(runtime.Call("voices", "--list"))!;
		string output = run.StandardOutput.ReadToEnd();
		string errors = run.StandardError.ReadToEnd();
		run.WaitForExit();
		if (run.ExitCode != 0)
			throw new InvalidOperationException(errors);
		return JsonNode.Parse(output)!.AsArray()
			.Select(v => new Voice((string)v!["id"]!, (string)v["name"]!, (bool)v["available"]!, (bool)v["learned"]!, (string)v["sample"]!)).ToList();
	}

	/// <summary>Builds the sample of a voice if there is none yet.</summary>
	public Task BuildSample(string voice) => Runtime.Run(runtime.Call("voices", "--name", voice), _ => { });

	/// <summary>One recording. "progress" gets the states in between.</summary>
	public async Task<JsonNode> Record(JsonObject request, Action<string> progress)
	{
		if (!Running)
		{
			var info = runtime.Call("serve");
			info.RedirectStandardInput = true;
			info.StandardInputEncoding = new System.Text.UTF8Encoding(false);
			service = Process.Start(info)!;
			service.ErrorDataReceived += (_, e) => { if (e.Data != null) Console.Error.WriteLine(e.Data); };
			service.BeginErrorReadLine();
		}
		await service!.StandardInput.WriteLineAsync(request.ToJsonString());
		await service.StandardInput.FlushAsync();
		while (await service.StandardOutput.ReadLineAsync() is { } line)
		{
			JsonNode answer = JsonNode.Parse(line)!;
			switch ((string?)answer["status"])
			{
				case "done": return answer;
				case "error": throw new InvalidOperationException((string?)answer["message"]);
				case "learning": progress("Stimme wird gelernt …"); break;
				case "loading": progress("Sprachmodell wird geladen …"); break;
				default: progress($"spricht ({(string?)answer["device"]}) …"); break;
			}
		}
		throw new InvalidOperationException("der Sprachdienst wurde beendet, siehe Konsole");
	}

	public void Stop()
	{
		if (Running)
			service!.Kill(true);	// only the service this window started
		service?.Dispose();
		service = null;
	}

	public static System.Diagnostics.ProcessStartInfo Ffmpeg(string source, string target)
	{
		var info = new ProcessStartInfo("ffmpeg") { UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true };
		foreach (string argument in new[] { "-v", "error", "-y", "-i", source, target })
			info.ArgumentList.Add(argument);
		return info;
	}

	public static void Play(string file)
	{
		ProcessStartInfo info;
		if (OperatingSystem.IsWindows())
		{
			info = new ProcessStartInfo("powershell") { CreateNoWindow = true };
			info.ArgumentList.Add("-NoProfile");
			info.ArgumentList.Add("-Command");
			info.ArgumentList.Add($"(New-Object Media.SoundPlayer '{file.Replace("'", "''")}').PlaySync()");
		}
		else
		{
			info = new ProcessStartInfo(File.Exists("/usr/bin/pw-play") ? "pw-play" : "ffplay");
			if (info.FileName == "ffplay")
			{
				info.ArgumentList.Add("-nodisp");
				info.ArgumentList.Add("-autoexit");
			}
			info.ArgumentList.Add(file);
		}
		using var player = Process.Start(info);
	}

	public void Dispose() => Stop();
}
