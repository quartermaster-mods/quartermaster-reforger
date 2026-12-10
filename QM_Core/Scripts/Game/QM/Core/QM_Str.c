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
}
