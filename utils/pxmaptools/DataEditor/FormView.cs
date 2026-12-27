using System.Globalization;
using System.Text.Json;
using System.Text.Json.Nodes;
using Avalonia;
using Avalonia.Controls;
using Avalonia.Layout;
using Avalonia.Media;

namespace PxData;

/// <summary>A form for any data file, its rows and choices come from the schema.</summary>
public sealed class FormView : ScrollViewer
{
	const int Shown = 80;	// rows of a long list at once

	readonly string gameDir;
	readonly Action changed;
	readonly Dictionary<string, List<string>> files = [];

	protected override Type StyleKeyOverride => typeof(ScrollViewer);

	public FormView(string gameDir, JsonNode root, Schema schema, Action changed)
	{
		this.gameDir = gameDir;
		this.changed = changed;
		Content = root is JsonObject or JsonArray ? Container(root, schema) : new TextBlock { Text = "edit this file as text" };
	}

	static string Start(Schema schema) => schema.Types.FirstOrDefault() ?? "string";

	static JsonNode New(Schema schema, string type) => type switch
	{
		"object" => new JsonObject(),
		"array" => new JsonArray(),
		"boolean" => JsonValue.Create(false),
		"number" or "integer" => JsonValue.Create(0),
		_ => JsonValue.Create(schema.Choices.FirstOrDefault() ?? ""),
	};

	/// <summary>Files of the game which a value with this key can name.</summary>
	List<string> Suggestions(string key)
	{
		(string folder, string pattern, bool relative) = key.ToLowerInvariant() switch
		{
			var k when k.Contains("model") => ("models", "*.mdl", false),
			var k when k.Contains("sprite") => ("sprites", "*.spr", false),
			var k when k.Contains("wave") || k.Contains("sound") || k is "right" or "left" => ("sound", "*.wav", true),	// sounds count from sound/
			_ => ("", "", false),
		};
		if (folder.Length == 0)
			return [];
		if (files.TryGetValue(folder, out var list))
			return list;
		string path = Path.Combine(gameDir, folder);
		list = Directory.Exists(path)
			? [.. Directory.EnumerateFiles(path, pattern, SearchOption.AllDirectories).Select(f => Path.GetRelativePath(relative ? path : gameDir, f).Replace('\\', '/')).Order()]
			: [];
		return files[folder] = list;
	}

	Control Container(JsonNode node, Schema schema)
	{
		var panel = new StackPanel { Spacing = 3, Margin = new Thickness(4) };
		var rows = new StackPanel { Spacing = 3 };
		var filter = new TextBox { PlaceholderText = "filter…", Width = 260, HorizontalAlignment = HorizontalAlignment.Left };

		void Fill()
		{
			rows.Children.Clear();
			var keys = node is JsonObject o ? o.Select(e => e.Key).ToList() : Enumerable.Range(0, node.AsArray().Count).Select(i => i.ToString()).ToList();
			filter.IsVisible = keys.Count > 12;
			var matching = keys.Where(k => filter.Text is not { Length: > 0 } t || k.Contains(t, StringComparison.OrdinalIgnoreCase)
				|| (node is JsonArray a && (a[int.Parse(k)]?.ToJsonString().Contains(t, StringComparison.OrdinalIgnoreCase) ?? false))).ToList();
			foreach (string key in matching.Take(Shown))
				rows.Children.Add(Row(node, schema, key, Fill));
			if (matching.Count > Shown)
				rows.Children.Add(new TextBlock { Text = $"{matching.Count - Shown} more, use the filter", Opacity = 0.6 });
		}

		var add = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 4 };
		if (node is JsonObject target)
		{
			var missing = new ComboBox { PlaceholderText = "add a field…", MinWidth = 200 };
			void FillMissing()
			{
				missing.ItemsSource = schema.Properties.Where(p => !target.ContainsKey(p)).ToList();
				missing.IsVisible = schema.Properties.Any(p => !target.ContainsKey(p));
			}
			FillMissing();
			missing.SelectionChanged += (_, _) =>
			{
				if (missing.SelectedItem is not string key)
					return;
				target[key] = New(schema.Property(key), Start(schema.Property(key)));
				changed();
				FillMissing();
				Fill();
			};
			add.Children.Add(missing);
			if (schema.Open)
			{
				var key = new TextBox { PlaceholderText = "new name", Width = 220 };
				var button = new Button { Content = "add" };
				button.Click += (_, _) =>
				{
					string name = (key.Text ?? "").Trim();
					if (name.Length == 0 || target.ContainsKey(name))
						return;
					target[name] = New(schema.Property(name), Start(schema.Property(name)));
					key.Text = "";
					filter.Text = name;
					changed();
					Fill();
				};
				add.Children.Add(key);
				add.Children.Add(button);
			}
		}
		else
		{
			var button = new Button { Content = "add an entry" };
			button.Click += (_, _) =>
			{
				var array = node.AsArray();
				var rules = schema.Item(array.Count);
				array.Add(New(rules, array.Count > 0 && array[^1] is JsonObject ? "object" : Start(rules)));
				filter.Text = "";
				changed();
				Fill();
			};
			add.Children.Add(button);
		}

		filter.TextChanged += (_, _) => Fill();
		panel.Children.Add(filter);
		panel.Children.Add(rows);
		panel.Children.Add(add);
		Fill();
		return panel;
	}

	Control Row(JsonNode parent, Schema schema, string key, Action refill)
	{
		bool array = parent is JsonArray;
		var value = array ? parent.AsArray()[int.Parse(key)] : parent[key];
		var rules = array ? schema.Item(int.Parse(key)) : schema.Property(key);
		var label = new TextBlock { Text = array ? $"{int.Parse(key) + 1}." : key, Width = array ? 36 : 200, VerticalAlignment = VerticalAlignment.Center };
		if (!array && !schema.Open && !schema.Properties.Contains(key))
			label.Foreground = Brushes.OrangeRed;
		var remove = new Button { Content = "✕", Padding = new Thickness(6, 2) };
		remove.Click += (_, _) =>
		{
			if (array)
				parent.AsArray().RemoveAt(int.Parse(key));
			else
				parent.AsObject().Remove(key);
			changed();
			refill();
		};
		void Set(JsonNode? v)
		{
			if (array)
				parent.AsArray()[int.Parse(key)] = v;
			else
				parent[key] = v;
			changed();
		}

		var head = new StackPanel { Orientation = Orientation.Horizontal, Spacing = 6 };
		head.Children.Add(remove);
		if (value is JsonObject or JsonArray)
		{
			// built when it is opened, the files can be large
			int count = value is JsonObject o ? o.Count : value.AsArray().Count;
			string summary = value.ToJsonString();
			var expander = new Expander
			{
				Header = $"{label.Text}   {(count == 0 ? "empty" : summary.Length > 70 ? summary[..70] + "…" : summary)}",
				HorizontalAlignment = HorizontalAlignment.Stretch,
			};
			expander.PropertyChanged += (_, e) =>
			{
				if (e.Property == Expander.IsExpandedProperty && expander.IsExpanded && expander.Content == null)
					expander.Content = Container(value, rules);
			};
			var line = new DockPanel();
			DockPanel.SetDock(head, Dock.Left);
			line.Children.Add(head);
			head.VerticalAlignment = VerticalAlignment.Top;
			head.Margin = new Thickness(0, 8, 6, 0);
			line.Children.Add(expander);
			return line;
		}

		head.Children.Add(label);
		head.Children.Add(Field(value, rules, array ? "" : key, Set));
		// values which may have several types
		var others = rules.Types.Where(t => t is "object" or "array").ToList();
		foreach (string type in others)
		{
			var change = new Button { Content = $"→ {type}" };
			change.Click += (_, _) =>
			{
				Set(New(rules, type));
				refill();
			};
			head.Children.Add(change);
		}
		return head;
	}

	Control Field(JsonNode? value, Schema rules, string key, Action<JsonNode?> set)
	{
		var kind = value?.GetValueKind() ?? JsonValueKind.Null;
		if (kind is JsonValueKind.True or JsonValueKind.False)
		{
			var box = new CheckBox { IsChecked = kind == JsonValueKind.True };
			box.IsCheckedChanged += (_, _) => set(JsonValue.Create(box.IsChecked == true));
			return box;
		}
		if (rules.Choices.Count > 0)
		{
			var choice = new ComboBox { ItemsSource = rules.Choices, SelectedItem = value?.ToString(), MinWidth = 220 };
			choice.SelectionChanged += (_, _) =>
			{
				if (choice.SelectedItem is string s)
					set(JsonValue.Create(s));
			};
			return choice;
		}
		bool number = kind == JsonValueKind.Number;
		string text = kind == JsonValueKind.String ? value!.GetValue<string>() : value?.ToJsonString() ?? "";
		var error = Brushes.OrangeRed;
		var suggestions = number ? [] : Suggestions(key);
		void Entered(Control control, string entered)
		{
			if (entered == text)
				return;
			// a field which takes numbers and strings keeps what was entered
			if (number || rules.Types.Count > 1 && rules.Types.Any(t => t is "number" or "integer"))
			{
				if (double.TryParse(entered, NumberStyles.Float, CultureInfo.InvariantCulture, out double d))
				{
					text = entered;
					set(JsonNode.Parse(d.ToString("R", CultureInfo.InvariantCulture)));
					control.ClearValue(Avalonia.Controls.Primitives.TemplatedControl.BorderBrushProperty);
					return;
				}
				if (number && !rules.Types.Contains("string"))
				{
					((Avalonia.Controls.Primitives.TemplatedControl)control).BorderBrush = error;
					return;
				}
			}
			text = entered;
			set(JsonValue.Create(entered));
		}
		if (suggestions.Count > 0)
		{
			var complete = new AutoCompleteBox { Text = text, ItemsSource = suggestions, FilterMode = AutoCompleteFilterMode.ContainsOrdinal, MinimumPrefixLength = 0, Width = 420 };
			complete.TextChanged += (_, _) => Entered(complete, complete.Text ?? "");
			complete.GotFocus += (_, _) =>
			{
				if (string.IsNullOrEmpty(complete.Text))
					complete.IsDropDownOpen = true;
			};
			return complete;
		}
		var input = new TextBox { Text = text, MinWidth = number ? 140 : 420 };
		input.TextChanged += (_, _) => Entered(input, input.Text ?? "");
		return input;
	}
}
