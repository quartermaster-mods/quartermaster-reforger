//! String helpers around engine limits (found 10 December 2026 on the group server): string.Substring returns at
//! most 8191 characters, so long loadouts and rule texts were cut and could no longer be read.
class QM_Str
{
	//! Characters taken per Substring call, below the engine's 8191
	static const int PIECE = 8000;

	//------------------------------------------------------------------------------------------------
	//! Substring of any length: joins pieces of at most PIECE characters
	static string Slice(string text, int start, int length)
	{
		if (length <= PIECE)
			return text.Substring(start, length);

		string result;
		int done;
		while (done < length)
		{
			int take = Math.Min(PIECE, length - done);
			result += text.Substring(start + done, take);
			done += take;
		}

		return result;
	}

	//------------------------------------------------------------------------------------------------
	//! Everything from start to the end of the text
	static string Tail(string text, int start)
	{
		return Slice(text, start, text.Length() - start);
	}

	//------------------------------------------------------------------------------------------------
	//! Lists (review 18 December 2026: about 15 copies of these loops, some trimmed and some not). A list is
	//! "US, BWAR" for people (loadouts.json, logs) and "a,b" in network texts; reading accepts both.
	//! \return the values joined with separator
	static string Join(notnull array<string> values, string separator = ", ")
	{
		string text;
		foreach (int i, string value : values)
		{
			if (i > 0)
				text += separator;

			text += value;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	static string JoinSet(notnull set<string> values, string separator = ", ")
	{
		string text;
		foreach (int i, string value : values)
		{
			if (i > 0)
				text += separator;

			text += value;
		}

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! Splits a comma list into outValues (cleared first): every entry trimmed, empty ones dropped
	static void SplitList(string text, notnull array<string> outValues)
	{
		outValues.Clear();
		array<string> parts = {};
		text.Split(",", parts, true);
		foreach (string part : parts)
		{
			part = part.Trim();
			if (!part.IsEmpty())
				outValues.Insert(part);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Adds the entries of a comma list to outValues (not cleared: a set keeps what it had); trimmed, empty dropped
	static void SplitSet(string text, notnull set<string> outValues)
	{
		array<string> values = {};
		SplitList(text, values);
		foreach (string value : values)
			outValues.Insert(value);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true if the comma list names value (trimmed entries)
	static bool ListContains(string list, string value)
	{
		array<string> values = {};
		SplitList(list, values);
		return values.Contains(value);
	}
}
