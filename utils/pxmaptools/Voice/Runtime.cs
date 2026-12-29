using System.Diagnostics;
using System.Formats.Tar;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json.Nodes;

namespace PxVoice;

/// <summary>The own Python with PyTorch (CUDA) and the speech model in one folder.</summary>
public sealed class Runtime
{
	const string Releases = "https://api.github.com/repos/astral-sh/python-build-standalone/releases/latest";
	const string TorchIndex = "https://download.pytorch.org/whl/cu128";	// knows the RTX 50 cards

	// chatterbox pins an older torch which does not know new cards, so it comes without its list
	static readonly string[][] Packages =
	[
		["torch==2.8.0", "torchaudio==2.8.0", "--index-url", TorchIndex],
		["--no-deps", "chatterbox-tts==0.1.7"],
		["numpy<2", "librosa==0.11.0", "s3tokenizer", "transformers==5.2.0", "diffusers==0.29.0", "resemble-perth", "conformer==0.3.2",
			"safetensors==0.5.3", "spacy-pkuseg", "pykakasi==2.3.0", "pyloudnorm", "omegaconf", "imageio-ffmpeg", "soundfile", "torch==2.8.0", "torchaudio==2.8.0"],
	];

	public string Home { get; }
	public string Root { get; }

	public Runtime(string root)
	{
		Root = root;
		string? set = Environment.GetEnvironmentVariable("FUSIONXT_VOICE_HOME");
		Home = !string.IsNullOrEmpty(set) ? set : OperatingSystem.IsWindows()
			? Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "fusionxt-voice")
			: Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile), ".local", "share", "fusionxt-voice");
		Directory.CreateDirectory(Home);
		using var resource = typeof(Runtime).Assembly.GetManifestResourceStream("voice_dialogue.py")!;
		using var file = File.Create(Script);
		resource.CopyTo(file);
	}

	string Script => Path.Combine(Home, "voice_dialogue.py");
	public string Python => OperatingSystem.IsWindows() ? Path.Combine(Home, "python", "python.exe") : Path.Combine(Home, "python", "bin", "python3");
	string Ready => Path.Combine(Home, "ready");
	public bool IsReady => File.Exists(Ready) && File.Exists(Python);

	/// <summary>A call of the script, with the own Python if it is set up.</summary>
	public ProcessStartInfo Call(params string[] arguments)
	{
		string system = OperatingSystem.IsWindows() ? "python" : "python3";
		var info = Info(File.Exists(Python) ? Python : system);
		info.ArgumentList.Add(Script);
		foreach (string argument in arguments)
			info.ArgumentList.Add(argument);
		return info;
	}

	ProcessStartInfo Info(string program)
	{
		var info = new ProcessStartInfo(program) { UseShellExecute = false, RedirectStandardOutput = true, RedirectStandardError = true,
			CreateNoWindow = true };
		info.Environment["FUSIONXT_ROOT"] = Root;
		info.Environment["FUSIONXT_VOICE_HOME"] = Home;
		info.Environment["PYTHONUNBUFFERED"] = "1";
		return info;
	}

	/// <summary>Runs a program and passes every line it says to "log".</summary>
	public static async Task<string> Run(ProcessStartInfo info, Action<string> log, CancellationToken cancel = default)
	{
		using var process = Process.Start(info)!;
		var output = new System.Text.StringBuilder();
		string last = "";
		void Line(string? line, bool keep)
		{
			if (line == null)
				return;
			lock (output)
			{
				if (keep)
					output.AppendLine(line);
				if (line.Length > 0)
					last = line;
			}
			log(line);
		}
		process.OutputDataReceived += (_, e) => Line(e.Data, true);
		process.ErrorDataReceived += (_, e) => Line(e.Data, false);
		process.BeginOutputReadLine();
		process.BeginErrorReadLine();
		try
		{
			await process.WaitForExitAsync(cancel);
		}
		catch (OperationCanceledException)
		{
			process.Kill(true);
			throw;
		}
		process.WaitForExit();
		return process.ExitCode == 0 ? output.ToString() : throw new InvalidOperationException(last);
	}

	public async Task Setup(Action<string> log, CancellationToken cancel = default)
	{
		File.Delete(Ready);
		if (!File.Exists(Python))
			await FetchPython(log, cancel);
		foreach (string[] packages in Packages)
		{
			var pip = Info(Python);
			foreach (string argument in new[] { "-m", "pip", "install", "--no-warn-script-location", "--progress-bar", "off" }.Concat(packages))
				pip.ArgumentList.Add(argument);
			await Run(pip, log, cancel);
		}
		log("lade das Sprachmodell …");
		await Run(Call("fetch"), log, cancel);
		File.WriteAllText(Ready, "torch 2.8.0 cu128, chatterbox 0.1.7\n");
		log("fertig eingerichtet");
	}

	async Task FetchPython(Action<string> log, CancellationToken cancel)
	{
		using var web = new HttpClient { Timeout = TimeSpan.FromMinutes(20) };
		web.DefaultRequestHeaders.UserAgent.ParseAdd("pxvoice");
		JsonNode release = JsonNode.Parse(await web.GetStringAsync(Releases, cancel))!;
		string platform = OperatingSystem.IsWindows() ? "x86_64-pc-windows-msvc" : "x86_64-unknown-linux-gnu";
		JsonNode asset = release["assets"]!.AsArray().FirstOrDefault(a => (string)a!["name"]! is var name && name.StartsWith("cpython-3.12.")
			&& name.EndsWith($"-{platform}-install_only.tar.gz"))
			?? throw new InvalidOperationException("kein passendes Python zum Herunterladen gefunden");

		string archive = Path.Combine(Home, "python.tar.gz");
		log($"lade {(string)asset["name"]!} …");
		await using (var from = await web.GetStreamAsync((string)asset["browser_download_url"]!, cancel))
		await using (var to = File.Create(archive))
			await from.CopyToAsync(to, cancel);

		string expected = (string?)asset["digest"] ?? throw new InvalidOperationException("die Veröffentlichung nennt keine Prüfsumme");
		await using (var read = File.OpenRead(archive))
			if (expected != "sha256:" + Convert.ToHexString(await SHA256.HashDataAsync(read, cancel)).ToLowerInvariant())
				throw new InvalidOperationException("Prüfsumme des Python-Archivs stimmt nicht");

		await using (var packed = File.OpenRead(archive))
		await using (var plain = new GZipStream(packed, CompressionMode.Decompress))
			await TarFile.ExtractToDirectoryAsync(plain, Home, true, cancel);	// holds the folder "python"
		File.Delete(archive);
	}
}
