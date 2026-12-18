//! Long network messages between the server and one player (review 18 December 2026). One RPC string of about
//! 9000 characters or more did not arrive whole (group server, 10 December 2026: the item rules), and the offer,
//! the preview, the admin list, the arsenal browser and the role manager grow with the modset and the group.
//! Every message is a list of fields, packed into one text ("length:field" for each field, so a field may hold any
//! character) and sent in parts of PART characters; the receiver puts the parts together by serial number.
class QM_Message
{
	//! Characters per part; well below the length that failed
	static const int PART = 2000;
	//! Most parts one message may have (800 000 characters); more is refused, so a client cannot make the server
	//! hold any amount of text
	static const int MAX_PARTS = 400;

	//! Server to owner
	static const int RULES = 1;
	static const int OFFER = 2;
	static const int PREVIEW = 3;
	static const int MANAGE_LIST = 4;
	static const int ARSENAL = 5;
	static const int ROLES = 6;
	static const int QUICK_SLOTS = 7;

	//! Owner to server
	static const int ASK_ARSENAL = 21;
	static const int ASK_ROLES = 22;
	static const int ASK_QUICK_SLOTS = 23;

	//------------------------------------------------------------------------------------------------
	//! \return the fields as one text: "length:field" for each, joined with + (CLAUDE.md rule 11)
	static string Pack(notnull array<string> fields)
	{
		string text;
		foreach (string field : fields)
			text += field.Length().ToString() + ":" + field;

		return text;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false if the text is not a packed message; outFields is cleared first
	static bool Unpack(string text, notnull array<string> outFields)
	{
		outFields.Clear();
		int length = text.Length();
		int position;
		while (position < length)
		{
			int colon = text.IndexOfFrom(position, ":");
			if (colon <= position)
				return false;

			int fieldLength = text.Substring(position, colon - position).ToInt();
			int start = colon + 1;
			if (fieldLength < 0 || start + fieldLength > length)
				return false;

			if (fieldLength > 0)
				outFields.Insert(QM_Str.Slice(text, start, fieldLength));
			else
				outFields.Insert(string.Empty);

			position = start + fieldLength;
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! Cuts a packed message into parts of PART characters; an empty message is one empty part
	static void Cut(string text, notnull array<string> outParts)
	{
		outParts.Clear();
		int length = text.Length();
		int count = Math.Max(1, (length + PART - 1) / PART);
		for (int i = 0; i < count; i++)
		{
			int start = i * PART;
			int partLength = Math.Min(PART, length - start);
			if (partLength > 0)
				outParts.Insert(text.Substring(start, partLength));
			else
				outParts.Insert(string.Empty);
		}
	}
}

//------------------------------------------------------------------------------------------------
//! Parts of one message still arriving
class QM_MessageParts
{
	int m_iChannel;
	int m_iMissing;
	ref array<string> m_aParts = {};
	ref array<bool> m_aHave = {};
}

//------------------------------------------------------------------------------------------------
//! Puts messages together on the receiving side, by serial number, so the parts of two messages may even cross
class QM_MessageAssembler
{
	//! Messages older than this many serials before the newest are dropped as lost
	protected static const int KEEP_SERIALS = 64;

	protected ref map<int, ref QM_MessageParts> m_mPending = new map<int, ref QM_MessageParts>();
	protected int m_iNewest = -1;

	//------------------------------------------------------------------------------------------------
	//! \return true when the message is complete: outText is the packed message
	bool Add(int channel, int serial, int index, int count, string part, out string outText)
	{
		if (count < 1 || count > QM_Message.MAX_PARTS || index < 0 || index >= count || part.Length() > QM_Message.PART)
			return false;

		QM_MessageParts pending = m_mPending.Get(serial);
		if (!pending)
		{
			pending = new QM_MessageParts();
			pending.m_iChannel = channel;
			pending.m_iMissing = count;
			pending.m_aParts.Resize(count);
			pending.m_aHave.Resize(count);
			m_mPending.Set(serial, pending);
			if (serial > m_iNewest)
				m_iNewest = serial;

			DropOld();
		}

		if (pending.m_iChannel != channel || pending.m_aParts.Count() != count)
			return false;

		if (!pending.m_aHave[index])
		{
			pending.m_aHave[index] = true;
			pending.m_iMissing--;
		}

		pending.m_aParts[index] = part;
		if (pending.m_iMissing > 0)
			return false;

		outText = string.Empty;
		foreach (string received : pending.m_aParts)
			outText += received;

		m_mPending.Remove(serial);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected void DropOld()
	{
		array<int> old = {};
		foreach (int serial, QM_MessageParts pending : m_mPending)
		{
			if (serial < m_iNewest - KEEP_SERIALS)
				old.Insert(serial);
		}

		foreach (int serial : old)
		{
			QM_Log.Warn("Net", "QM_Message_Dropped", string.Format("message %1 (channel %2) dropped with %3 parts missing", serial, m_mPending.Get(serial).m_iChannel, m_mPending.Get(serial).m_iMissing));
			m_mPending.Remove(serial);
		}
	}
}
