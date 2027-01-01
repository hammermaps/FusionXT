using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Input.Platform;
using Avalonia.Layout;
using Avalonia.Media;
using Avalonia.Platform.Storage;

namespace PxVoice;

public sealed class MainWindow : Window
{
	sealed record Take(string Voice, string Text, string File, double Seconds)
	{
		public override string ToString() => $"{Path.GetFileName(File),-24} {Seconds,5:0.0} s   {Text}";
	}

	readonly Runtime runtime;
	readonly Backend backend;
	readonly TextBlock environment = new() { TextWrapping = TextWrapping.Wrap };
	readonly TextBox log = new() { IsReadOnly = true, AcceptsReturn = true, Height = 420, FontFamily = new FontFamily("monospace"), FontSize = 11 };
	readonly Button setup_ = new() { Content = "Einrichten (lädt rund 10 GB)" };
	readonly TextBox url = new() { Text = "http://127.0.0.1:41741/v1", Width = 300 };
	readonly TextBox token = new() { PasswordChar = '*', Width = 300, PlaceholderText = "API-Token, falls LM Studio eines verlangt" };
	readonly ComboBox model = new() { Width = 360 };
	readonly TextBox scene = new() { AcceptsReturn = true, TextWrapping = TextWrapping.Wrap, Height = 90,
		PlaceholderText = "Was passiert, und worüber reden sie?" };
	readonly TextBox speakers = new() { Text = "basis=barney, sani=grunt, pionier=grunt", Width = 460 };
	readonly TextBox dialogue = new() { Text = "szene1", Width = 200 };
	readonly TextBox written = new() { AcceptsReturn = true, Height = 220, TextWrapping = TextWrapping.Wrap,
		PlaceholderText = "sprecher: Text (eine Zeile je Satz, hier kann alles geändert werden)" };
	readonly ComboBox npc = new() { Width = 320 };
	readonly TextBlock sample = new() { FontSize = 11, Opacity = 0.6, TextWrapping = TextWrapping.Wrap };
	readonly TextBox text = new() { AcceptsReturn = true, TextWrapping = TextWrapping.Wrap, Height = 140,
		PlaceholderText = "Was soll gesagt werden? Jede Zeile wird eine eigene Aufnahme." };
	readonly ComboBox language = new() { ItemsSource = new[] { "Deutsch", "English" }, SelectedIndex = 0, Width = 140 };
	readonly CheckBox radio = new() { Content = "als Funkspruch (Anfang, Verzerrung, Ende)" };
	readonly Slider distortion = new() { Minimum = 0, Maximum = 1, Value = 0.5, Width = 200 };
	readonly Slider excited = new() { Minimum = 0.2, Maximum = 1.2, Value = 0.5, Width = 240 };
	readonly Slider pace = new() { Minimum = 0.2, Maximum = 0.8, Value = 0.5, Width = 240 };
	readonly NumericUpDown take = new() { Value = 1, Minimum = 1, Maximum = 999, Increment = 1, FormatString = "0", Width = 130 };
	readonly TextBox name = new() { Text = "zeile", Width = 200 };
	readonly Button generate = new() { Content = "Erzeugen" };
	readonly ListBox results = new() { Height = 220, FontFamily = new FontFamily("monospace") };
	readonly TextBlock status = new() { TextWrapping = TextWrapping.Wrap };
	readonly TextBlock status2 = new() { TextWrapping = TextWrapping.Wrap };
	readonly TextBox newVoice = new() { PlaceholderText = "Name der neuen Stimme", Width = 200 };
	string? ownSample;

	string Output => Path.Combine(runtime.Root, "build", "voice", "story");

	public MainWindow(Runtime runtime)
	{
		this.runtime = runtime;
		backend = new Backend(runtime);
		Title = "pxvoice - Sprache aus Stimmproben";
		Width = 940;
		Height = 800;

		npc.ItemsSource = backend.Voices();
		npc.SelectionChanged += (_, _) => { ownSample = null; ShowSample(); };
		npc.SelectedIndex = 0;

		var listen = new Button { Content = "Stimmprobe anhören" };
		listen.Click += async (_, _) =>
		{
			try
			{
				if (ownSample == null && npc.SelectedItem is Voice voice)
					await backend.BuildSample(voice.Id);
				Backend.Play(ownSample ?? ((Voice)npc.SelectedItem!).Sample);
			}
			catch (Exception error)
			{
				status.Text = error.Message;
			}
		};
		var own = new Button { Content = "Eigene Probe …" };
		own.Click += async (_, _) =>
		{
			var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions { Title = "Stimmprobe (10 bis 30 Sekunden Sprache)",
				FileTypeFilter = [new FilePickerFileType("Ton") { Patterns = ["*.wav", "*.mp3", "*.ogg", "*.flac"] }] });
			if (files.Count > 0)
			{
				ownSample = files[0].TryGetLocalPath();
				ShowSample();
			}
		};
		generate.Click += async (_, _) => await Generate();

		var play = new Button { Content = "Anhören" };
		play.Click += (_, _) => Guard(() => { if (results.SelectedItem is Take chosen) Backend.Play(chosen.File); });
		results.DoubleTapped += (_, _) => Guard(() => { if (results.SelectedItem is Take chosen) Backend.Play(chosen.File); });
		var install = new Button { Content = "Ins Spiel übernehmen" };
		install.Click += (_, _) => Guard(Install);
		var copy = new Button { Content = "Dialogzeilen kopieren" };
		copy.Click += async (_, _) => await Copy();

		var learnAll = new Button { Content = "Alle Spielstimmen lernen" };
		learnAll.Click += async (_, _) => await Learn(((List<Voice>)npc.ItemsSource!).Where(v => v.Available && !v.Learned).Select(v => v.Id).ToList(), null);
		var learnFiles = new Button { Content = "Aus Dateien lernen …" };
		learnFiles.Click += async (_, _) => await LearnFromFiles();

		var panel = new StackPanel { Margin = new Thickness(16), Spacing = 10 };
		panel.Children.Add(Row(Label("NPC"), npc, listen, own));
		panel.Children.Add(sample);
		panel.Children.Add(Row(Label("Stimmen"), learnAll, newVoice, learnFiles));
		panel.Children.Add(text);
		panel.Children.Add(Row(Label("Sprache"), language, radio));
		panel.Children.Add(Row(Label("Funk"), distortion, new TextBlock { Text = "Stärke der Verzerrung", VerticalAlignment = VerticalAlignment.Center }));
		panel.Children.Add(Row(Label("Erregung"), excited, Label("Tempo"), pace));
		panel.Children.Add(Row(Label("Variante"), take, Label("Dateiname"), name, generate));
		panel.Children.Add(results);
		var transmit = new Button { Content = "Auswahl als Funkspruch" };
		transmit.Click += async (_, _) => await Transmit();
		panel.Children.Add(Row(play, transmit, install, copy));
		panel.Children.Add(status);
		var tabs = new TabControl();
		tabs.Items.Add(new TabItem { Header = "Sprechen", Content = new ScrollViewer { Content = panel } });
		tabs.Items.Add(new TabItem { Header = "Gespräch (LM Studio)", Content = new ScrollViewer { Content = Conversation() } });
		tabs.Items.Add(new TabItem { Header = "Einrichtung", Content = new ScrollViewer { Content = Setup() } });
		if (!runtime.IsReady)
			tabs.SelectedIndex = 2;
		Content = tabs;
		Closed += (_, _) => backend.Dispose();
	}

	StackPanel Conversation()
	{
		var models = new Button { Content = "Modelle abfragen" };
		models.Click += async (_, _) => await Ask(async () =>
		{
			string list = await Script("models", "--url", url.Text ?? "");
			model.ItemsSource = JsonNode.Parse(list)!.AsArray().Select(m => (string)m!).ToList();
			model.SelectedIndex = 0;
			status2.Text = "LM Studio antwortet";
		});
		var write = new Button { Content = "Gespräch schreiben lassen" };
		write.Click += async (_, _) => await Ask(Write);
		var record = new Button { Content = "Alle Zeilen vertonen" };
		record.Click += async (_, _) => await Ask(RecordDialogue);

		var panel = new StackPanel { Margin = new Thickness(16), Spacing = 10 };
		panel.Children.Add(Row(Label("Server"), url, token));
		panel.Children.Add(Row(Label("Modell"), model, models));
		panel.Children.Add(scene);
		panel.Children.Add(Row(Label("Sprecher"), speakers, Label("Name"), dialogue));
		panel.Children.Add(write);
		panel.Children.Add(written);
		panel.Children.Add(record);
		panel.Children.Add(status2);
		return panel;
	}

	StackPanel Setup()
	{
		var stop = new Button { Content = "Sprachdienst beenden (gibt die Grafikkarte frei)" };
		stop.Click += (_, _) => { backend.Stop(); environment.Text = "Sprachdienst beendet"; };
		setup_.Click += async (_, _) =>
		{
			setup_.IsEnabled = false;
			try
			{
				backend.Stop();
				await runtime.Setup(line => Avalonia.Threading.Dispatcher.UIThread.Post(() =>
				{
					string next = (log.Text ?? "") + line + "\n";
					log.Text = next.Length > 20000 ? next[^20000..] : next;
					log.CaretIndex = log.Text.Length;
				}));
				ShowRuntime();
			}
			catch (Exception error)
			{
				environment.Text = "Einrichtung abgebrochen: " + error.Message;
			}
			setup_.IsEnabled = true;
		};
		ShowRuntime();
		var panel = new StackPanel { Margin = new Thickness(16), Spacing = 10 };
		panel.Children.Add(environment);
		panel.Children.Add(Row(setup_, stop));
		panel.Children.Add(log);
		return panel;
	}

	void ShowRuntime() => environment.Text = (runtime.IsReady ? "Laufzeit ist eingerichtet: " : "Noch nicht eingerichtet: ")
		+ runtime.Home + "\nEigenes Python mit PyTorch (CUDA), Sprachmodell und ffmpeg. Ist die Grafikkarte belegt, spricht die CPU.";

	// the output of one call of the script
	async Task<string> Script(params string[] arguments)
	{
		var info = runtime.Call(arguments);
		if (!string.IsNullOrEmpty(token.Text))
			info.Environment["LM_API_TOKEN"] = token.Text;
		return await Runtime.Run(info, Console.WriteLine);
	}

	async Task Ask(Func<Task> what)
	{
		try
		{
			status2.Text = "einen Moment …";
			await what();
		}
		catch (Exception error)
		{
			status2.Text = error.Message;
		}
	}

	// "name=voice, ..." as typed by the user
	Dictionary<string, string> Speakers() => (speakers.Text ?? "").Split(',', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries)
		.Select(s => s.Split('=', 2, StringSplitOptions.TrimEntries))
		.ToDictionary(s => s[0], s => s.Length > 1 ? s[1] : "grunt", StringComparer.OrdinalIgnoreCase);

	async Task Write()
	{
		string file = Path.Combine(runtime.Root, "build", "voice", "dialogue.json");
		Directory.CreateDirectory(Path.GetDirectoryName(file)!);
		File.Delete(file);
		var arguments = new List<string> { "write", file, scene.Text ?? "", "--id", dialogue.Text ?? "szene1", "--url", url.Text ?? "",
			"--speakers", string.Join(",", Speakers().Select(s => $"{s.Key}={s.Value}")), "--lang", language.SelectedIndex == 0 ? "de" : "en" };
		if (model.SelectedItem is string chosen)
			arguments.AddRange(["--model", chosen]);
		await Script(arguments.ToArray());
		var lines = JsonNode.Parse(File.ReadAllText(file))!["dialogues"]![dialogue.Text ?? "szene1"]!["lines"]!.AsArray();
		written.Text = string.Join("\n", lines.Select(l => $"{(string)l!["speaker"]!}: {(string)l["text"]!}"));
		status2.Text = "geschrieben: lesen, ändern, dann vertonen";
	}

	async Task RecordDialogue()
	{
		var voices = Speakers();
		var takes = new List<Take>();
		foreach (string row in (written.Text ?? "").Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
		{
			var parts = row.Split(':', 2, StringSplitOptions.TrimEntries);
			if (parts.Length < 2)
				continue;
			string voice = voices.GetValueOrDefault(parts[0], "grunt");
			takes.Add(await Record(voice, null, parts[0], parts[1], dialogue.Text ?? "szene1", parts[0] == voices.Keys.FirstOrDefault(), status2));
		}
		status2.Text = takes.Count > 0 ? $"{takes.Count} Aufnahmen stehen im Reiter Sprechen" : "keine Zeilen wie \"sprecher: Text\"";
	}

	async Task<Take> Record(string voice, string? sampleFile, string speaker, string line, string stem, bool overRadio, TextBlock state)
	{
		stem = Regex.Replace(stem.ToLowerInvariant(), "[^a-z0-9_]", "_");
		if (stem.Length == 0)
			stem = "zeile";
		int number = 1;
		string file;
		do
			file = Path.Combine(Output, $"{stem}_{number++:00}.ogg");
		while (File.Exists(file));
		var answer = await backend.Record(new JsonObject
		{
			["voice"] = voice, ["sample"] = sampleFile, ["text"] = line, ["out"] = file,
			["lang"] = language.SelectedIndex == 0 ? "de" : "en", ["radio"] = overRadio,
			["strength"] = distortion.Value, ["exaggeration"] = excited.Value, ["cfg"] = pace.Value, ["seed"] = (int)(take.Value ?? 1),
		}, text => state.Text = text);
		var made = new Take(speaker, line, file, (double)answer["seconds"]!);
		results.Items.Add(made);
		results.SelectedItem = made;
		state.Text = $"fertig: {file}";
		return made;
	}

	static TextBlock Label(string caption) => new() { Text = caption, VerticalAlignment = VerticalAlignment.Center, MinWidth = 70 };

	static StackPanel Row(params Control[] controls)
	{
		var row = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 10 };
		row.Children.AddRange(controls);
		return row;
	}

	void ShowSample()
	{
		sample.Text = ownSample != null ? $"eigene Probe: {ownSample}" : npc.SelectedItem is Voice voice ? $"Probe aus den Spielklängen: {voice.Sample}" : "";
	}

	void Guard(Action action)
	{
		try
		{
			action();
		}
		catch (Exception error)
		{
			status.Text = error.Message;
		}
	}

	async Task Learn(List<string> names, List<string>? files)
	{
		if (names.Count == 0)
		{
			status.Text = "alle Stimmen mit Spielklängen sind schon gelernt";
			return;
		}
		try
		{
			foreach (string voice in names)
			{
				var request = new JsonObject { ["learn"] = voice };
				if (files != null)
					request["files"] = new JsonArray(files.Select(f => (JsonNode)f).ToArray());
				var answer = await backend.Record(request, state => status.Text = $"{voice}: {state}");
				status.Text = $"{voice}: aus {(int)answer["clips"]!} Aufnahmen gelernt und gespeichert";
			}
			var voices = backend.Voices();
			npc.ItemsSource = voices;
			npc.SelectedItem = voices.FirstOrDefault(v => v.Id == names[^1]);
		}
		catch (Exception error)
		{
			status.Text = error.Message;
		}
	}

	async Task LearnFromFiles()
	{
		string voice = Regex.Replace((newVoice.Text ?? "").Trim().ToLowerInvariant(), "[^a-z0-9_]", "_");
		if (voice.Length == 0)
		{
			status.Text = "erst einen Namen für die Stimme eingeben";
			return;
		}
		var files = await StorageProvider.OpenFilePickerAsync(new FilePickerOpenOptions { Title = "Aufnahmen dieser Stimme (nur Sprache)",
			AllowMultiple = true, FileTypeFilter = [new FilePickerFileType("Ton") { Patterns = ["*.wav", "*.mp3", "*.ogg", "*.flac"] }] });
		if (files.Count > 0)
			await Learn([voice], files.Select(f => f.TryGetLocalPath()!).ToList());
	}

	// the radio over a take that is there, always from its clean version
	async Task Transmit()
	{
		if (results.SelectedItem is not Take chosen)
		{
			status.Text = "erst eine Aufnahme auswählen";
			return;
		}
		try
		{
			string clean = Path.Combine(Path.GetDirectoryName(chosen.File)!, "clean", Path.GetFileNameWithoutExtension(chosen.File) + ".wav");
			if (!File.Exists(clean))
			{
				Directory.CreateDirectory(Path.GetDirectoryName(clean)!);
				await Runtime.Run(Backend.Ffmpeg(chosen.File, clean), _ => { });
			}
			var answer = await backend.Record(new JsonObject { ["radio_file"] = clean, ["out"] = chosen.File, ["strength"] = distortion.Value },
				state => status.Text = state);
			int at = results.SelectedIndex;
			results.Items[at] = chosen with { Seconds = (double)answer["seconds"]! };
			results.SelectedIndex = at;
			Backend.Play(chosen.File);
			status.Text = $"als Funkspruch gespeichert, sauber liegt sie in {clean}";
		}
		catch (Exception error)
		{
			status.Text = error.Message;
		}
	}

	async Task Generate()
	{
		var lines = (text.Text ?? "").Split('\n', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries);
		if (lines.Length == 0 || npc.SelectedItem is not Voice voice)
		{
			status.Text = "erst einen NPC wählen und Text eingeben";
			return;
		}
		if (!voice.Available && ownSample == null)
		{
			status.Text = "für diesen NPC gibt es keine Spielklänge, wähle eine eigene Probe";
			return;
		}
		generate.IsEnabled = false;
		try
		{
			foreach (string line in lines)
				await Record(voice.Id, ownSample, voice.Id, line, name.Text ?? "", radio.IsChecked == true, status);
		}
		catch (Exception error)
		{
			status.Text = error.Message;
		}
		finally
		{
			generate.IsEnabled = true;
		}
	}


	void Install()
	{
		string target = Path.Combine(runtime.Root, "mod", "fusionxt", "sound", "story");
		Directory.CreateDirectory(target);
		var takes = results.Items.OfType<Take>().ToList();
		foreach (var made in takes)
			File.Copy(made.File, Path.Combine(target, Path.GetFileName(made.File)), true);
		status.Text = $"{takes.Count} Aufnahmen nach {target} kopiert";
	}

	async Task Copy()
	{
		var options = new JsonSerializerOptions { Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping };
		string lines = string.Join(",\n", results.Items.OfType<Take>().Select(made => new JsonObject
		{
			["speaker"] = made.Voice, ["text"] = made.Text, ["sound"] = "story/" + Path.GetFileName(made.File), ["duration"] = made.Seconds,
		}.ToJsonString(options)));
		if (Clipboard != null && lines.Length > 0)
		{
			await Clipboard.SetTextAsync(lines);
			status.Text = "Zeilen für \"lines\" in <karte>_dialogues.json liegen in der Zwischenablage";
		}
	}
}
