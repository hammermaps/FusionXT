using System.Text;
using System.Text.Encodings.Web;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace PxData;

/// <summary>Reading and writing of the data files; a comment at the top survives.</summary>
public static class JsonFile
{
	static readonly JsonDocumentOptions Lenient = new() { CommentHandling = JsonCommentHandling.Skip, AllowTrailingCommas = true };
	static readonly JsonSerializerOptions Plain = new() { Encoder = JavaScriptEncoder.UnsafeRelaxedJsonEscaping };

	/// <summary>Throws InvalidDataException with the line for text which is no JSON.</summary>
	public static JsonNode Parse(string text)
	{
		try
		{
			var node = JsonNode.Parse(text, null, Lenient) ?? throw new InvalidDataException("the file is empty");
			Touch(node);	// objects report double keys only when they are read
			return node;
		}
		catch (JsonException e)
		{
			throw new InvalidDataException($"line {e.LineNumber + 1}: {e.Message.Split(" LineNumber")[0]}");
		}
		catch (ArgumentException e)
		{
			throw new InvalidDataException($"a key is there twice: {e.Message.Split(" (")[0]}");
		}
	}

	static void Touch(JsonNode? node)
	{
		if (node is JsonObject o)
			foreach (var (_, child) in o)
				Touch(child);
		else if (node is JsonArray a)
			foreach (var child in a)
				Touch(child);
	}

	static int HeaderLength(string text)
	{
		int at = 0;
		while (at < text.Length)
		{
			if (char.IsWhiteSpace(text[at]) || text[at] == '\uFEFF')
				at++;
			else if (string.CompareOrdinal(text, at, "//", 0, 2) == 0)
				at = text.IndexOf('\n', at) is >= 0 and var end ? end + 1 : text.Length;
			else if (string.CompareOrdinal(text, at, "/*", 0, 2) == 0)
				at = text.IndexOf("*/", at + 2, StringComparison.Ordinal) is >= 0 and var close ? close + 2 : text.Length;
			else break;
		}
		return at;
	}

	/// <summary>True if comments would be lost when the file is written from the tree.</summary>
	public static bool HasInnerComments(string text)
	{
		bool quoted = false;
		for (int i = HeaderLength(text); i + 1 < text.Length; i++)
		{
			if (text[i] == '\\' && quoted)
				i++;
			else if (text[i] == '"')
				quoted = !quoted;
			else if (!quoted && text[i] == '/' && text[i + 1] is '/' or '*')
				return true;
		}
		return false;
	}

	public static string Write(JsonNode node, string previous)
	{
		var text = new StringBuilder(previous[..HeaderLength(previous)].TrimStart('\uFEFF'));
		Write(text, node, 0);
		return text.Append('\n').ToString();
	}

	// short lists and objects stay on one line, like the files are written by hand
	static void Write(StringBuilder text, JsonNode? node, int depth)
	{
		bool flat = node is JsonArray a && a.All(c => c is null or JsonValue) || node is JsonObject o && o.All(e => e.Value is null or JsonValue);
		if (node is null or JsonValue)
		{
			text.Append(node?.ToJsonString(Plain) ?? "null");
			return;
		}
		var entries = node is JsonObject obj
			? obj.Select(e => (key: JsonValue.Create(e.Key)!.ToJsonString(Plain) + ": ", value: e.Value)).ToList()
			: node.AsArray().Select(v => (key: "", value: v)).ToList();
		(char open, char close) = node is JsonObject ? ('{', '}') : ('[', ']');
		if (entries.Count == 0)
		{
			text.Append(open).Append(close);
			return;
		}
		if (flat && depth > 0 && (node is JsonArray || entries.Sum(e => e.key.Length + (e.value?.ToJsonString(Plain).Length ?? 4) + 2) < 140))
		{
			text.Append(open).Append(' ').AppendJoin(", ", entries.Select(e => e.key + (e.value?.ToJsonString(Plain) ?? "null"))).Append(' ').Append(close);
			return;
		}
		text.Append(open).Append('\n');
		for (int i = 0; i < entries.Count; i++)
		{
			text.Append('\t', depth + 1).Append(entries[i].key);
			Write(text, entries[i].value, depth + 1);
			text.Append(i + 1 < entries.Count ? ",\n" : "\n");
		}
		text.Append('\t', depth).Append(close);
	}

	/// <summary>Keeps the version before the first change next to the file.</summary>
	public static void Save(string path, string content)
	{
		if (File.Exists(path) && !File.Exists(path + ".bak"))
			File.Copy(path, path + ".bak");
		Directory.CreateDirectory(Path.GetDirectoryName(path)!);
		File.WriteAllText(path, content);
	}
}
