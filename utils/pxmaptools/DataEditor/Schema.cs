using System.Reflection;
using System.Text;
using System.Text.Json;
using System.Text.Json.Nodes;
using System.Text.RegularExpressions;

namespace PxData;

/// <summary>A JSON schema as far as the game code uses it.</summary>
public sealed class Schema(JsonObject node, JsonObject root)
{
	public static readonly Schema Any = new([], []);

	static readonly JsonDocumentOptions Lenient = new() { CommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true };

	public static Schema Parse(string text)
	{
		var root = JsonNode.Parse(text, null, Lenient)!.AsObject();
		return new Schema(root, root);
	}

	/// <summary>The string which a source file of the game assigns to a variable.</summary>
	public static Schema FromSource(string file, string variable, int occurrence = 0)
	{
		using var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(file) ?? throw new InvalidDataException($"{file} is not built in");
		string source = new StreamReader(stream).ReadToEnd();
		var found = Regex.Matches(source, $@"\b{variable}\s*=\s*(?=R?""|[A-Z_]{{4,}})");
		if (found.Count <= occurrence)
			throw new InvalidDataException($"no schema {variable} in {file}");
		return Parse(Literal(source, found[occurrence].Index + found[occurrence].Length));
	}

	// a run of string literals and of macros which stand for one
	static string Literal(string source, int at)
	{
		var text = new StringBuilder();
		while (true)
		{
			while (at < source.Length && char.IsWhiteSpace(source[at]))
				at++;
			var raw = Regex.Match(source[at..Math.Min(source.Length, at + 20)], @"^R""([a-z]*)\(");
			if (raw.Success)
			{
				int start = at + raw.Length, end = source.IndexOf(")" + raw.Groups[1].Value + "\"", start, StringComparison.Ordinal);
				text.Append(source, start, end - start);
				at = end + raw.Groups[1].Length + 2;
			}
			else if (at < source.Length && source[at] == '"')
			{
				for (at++; at < source.Length && source[at] != '"'; at++)
				{
					if (source[at] == '\\')
						at++;
					text.Append(source[at]);
				}
				at++;
			}
			else
			{
				var name = Regex.Match(source[at..Math.Min(source.Length, at + 64)], "^[A-Z_]{4,}");
				if (!name.Success)
					return text.ToString();
				var define = Regex.Match(source, $@"#define\s+{name.Value}\s+");
				if (define.Success)
					text.Append(Literal(source, define.Index + define.Length));
				at += name.Length;
			}
		}
	}

	Schema Resolve(JsonNode? n)
	{
		if (n is not JsonObject o)
			return Any;
		for (int depth = 0; depth < 8 && (string?)o["$ref"] is { } path && path.StartsWith("#/"); depth++)
		{
			JsonNode? target = root;
			foreach (string part in path[2..].Split('/'))
				target = target?[part];
			if (target is not JsonObject next)
				return Any;
			o = next;
		}
		return new Schema(o, root);
	}

	public IReadOnlyList<string> Types => node["type"] switch
	{
		JsonArray many => [.. many.Select(t => (string)t!)],
		JsonValue one => [(string)one!],
		_ => node["properties"] != null || node["additionalProperties"] is JsonObject ? ["object"] : [],
	};

	public IReadOnlyList<string> Choices => node["enum"] is JsonArray values ? [.. values.Select(v => v!.ToString())] : [];

	public IEnumerable<string> Properties => node["properties"] is JsonObject p ? p.Select(e => e.Key) : [];

	/// <summary>True if the object may have keys which the schema does not name.</summary>
	public bool Open => node["patternProperties"] != null || node["additionalProperties"] is not JsonValue v || v.GetValue<bool>();

	JsonObject? Pattern(string name) => (node["patternProperties"] as JsonObject)?.FirstOrDefault(e => System.Text.RegularExpressions.Regex.IsMatch(name, e.Key)).Value as JsonObject;

	public Schema Property(string name) => node["properties"] is JsonObject p && p.ContainsKey(name) ? Resolve(p[name]) : Resolve(Pattern(name) ?? node["additionalProperties"] as JsonObject);

	/// <summary>Rules of one entry of a list; "items" may name them for every place.</summary>
	public Schema Item(int index) => node["items"] is JsonArray places
		? Resolve(index < places.Count ? places[index] as JsonObject : null) : Resolve(node["items"] as JsonObject);

	static string TypeOf(JsonNode? v) => v switch
	{
		null => "null",
		JsonObject => "object",
		JsonArray => "array",
		JsonValue value => value.GetValueKind() switch
		{
			JsonValueKind.String => "string",
			JsonValueKind.True or JsonValueKind.False => "boolean",
			_ => value.ToJsonString().All(c => char.IsAsciiDigit(c) || c == '-') ? "integer" : "number",
		},
		_ => "null",
	};

	public void Validate(JsonNode? value, string path, List<string> errors)
	{
		void Error(string text) => errors.Add($"{(path.Length == 0 ? "file" : path)}: {text}");
		string type = TypeOf(value);
		var allowed = Types;
		if (allowed.Count > 0 && !allowed.Contains(type) && !(type == "integer" && allowed.Contains("number")))
		{
			Error($"{type} instead of {string.Join(" or ", allowed)}");
			return;
		}
		if (Choices.Count > 0 && value != null && !Choices.Contains(value.ToString()))
			Error($"\"{value}\" is none of {string.Join(", ", Choices)}");
		switch (value)
		{
		case JsonObject o:
			foreach (var required in node["required"] as JsonArray ?? [])
				if (!o.ContainsKey((string)required!))
					Error($"\"{required}\" is missing");
			foreach (var (key, child) in o)
			{
				bool refused = node["additionalProperties"] is JsonValue no && !no.GetValue<bool>();
				if (refused && !Properties.Contains(key) && Pattern(key) == null)
					Error($"\"{key}\" is unknown");
				else
					Property(key).Validate(child, path.Length == 0 ? key : $"{path}.{key}", errors);
			}
			break;
		case JsonArray a:
			if (node["maxItems"] is { } most && a.Count > (int)most)
				Error($"more than {most} entries");
			if (node["minItems"] is { } least && a.Count < (int)least)
				Error($"fewer than {least} entries");
			for (int i = 0; i < a.Count; i++)
				Item(i).Validate(a[i], $"{path}[{i}]", errors);
			break;
		default:
			if (type == "string")
			{
				int length = value!.GetValue<string>().Length;
				if (node["maxLength"] is { } longest && length > (int)longest)
					Error($"longer than {longest} characters");
				if (node["minLength"] is { } shortest && length < (int)shortest)
					Error($"shorter than {shortest} characters");
			}
			else if (type is "number" or "integer")
			{
				double number = double.Parse(value!.ToJsonString(), System.Globalization.CultureInfo.InvariantCulture);
				if (node["minimum"] is { } min && number < (double)min)
					Error($"less than {min}");
				if (node["maximum"] is { } max && number > (double)max)
					Error($"more than {max}");
			}
			break;
		}
	}
}
