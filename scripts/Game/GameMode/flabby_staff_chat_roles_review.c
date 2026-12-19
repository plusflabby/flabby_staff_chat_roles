class FCR_Review
{
	ref array<string> descriptions = {};
	ref array<string> before = {};
	ref array<string> after = {};
	ref array<string> effects = {};
	ref array<int> remove = {};
	ref array<string> affected = {};
	string original;
	bool stale;

	static int Leap(int year)
	{
		if (year%4==0 && (year%100!=0 || year%400==0)) return 1;
		return 0;
	}

	static string Date(int utc)
	{
		if (!utc) return "Unknown";
		int days = utc / 86400;
		int y = 1970;
		while (days >= 365 + Leap(y))
		{
			days -= 365 + Leap(y);
			y++;
		}
		array<int> months = {31,28,31,30,31,30,31,31,30,31,30,31};
		months[1] = 28 + Leap(y);
		int m = 1;
		while (days >= months[m-1])
		{
			days -= months[m-1];
			m++;
		}
		int d = days+1;
		int h = utc/3600%24;
		int min = utc/60%60;
		return string.Format("%1-%2-%3 %4:%5",y,m.ToString(2),d.ToString(2),h.ToString(2),min.ToString(2));
	}

	static string Describe(FCR_State s, FCR_Edit e)
	{
		string action = e.action;
		if (action == "role" || action == "delete") return action+"   "+e.key+"   "+e.value;
		if (action == "names") return "Update saved names";
		if (action == "strict") return "Require matching identity";
		if (action == "clearRoles") return "Clear roles and assignments";
		if (action == "clearPlayers") return "Clear assignments";
		return action+"   "+s.Display(e.key)+"   "+e.value;
	}

	string ValueOf(FCR_State s, FCR_Edit e, bool applied)
	{
		if (e.action == "role" || e.action == "delete")
		{
			if (applied && e.action == "role") return FCR_Archive.Summary(s.Role(e.value));
			return FCR_Archive.Summary(s.Role(e.key));
		}
		if (e.action == "names") return OnOff(s.config.m_bUpdatePlayerNamesOnConnections);
		if (e.action == "strict") return OnOff(s.config.m_bRequireNameAndGuidMatch);
		if (e.action == "allow" || e.action == "deny") return "Manager "+OnOff(s.managers.Contains(e.key));
		if (e.action == "forget") return "Profile "+OnOff(s.archive.FindProfile(e.key)!=null);
		if (e.action.StartsWith("clear")) return string.Format("%1 roles / %2 records",s.config.GetRoles().Count(),s.config.GetPlayers().Count());
		flabbyStaffChatRolesConfigPlayer p = s.Player(e.key);
		if (!p || p.m_aRoles.IsEmpty()) return "Unassigned";
		return string.Join(" | ",s.Ordered(p),true);
	}

	string OnOff(bool value)
	{
		if (value) return "ON";
		return "OFF";
	}

	void Track(FCR_State s, FCR_Edit e)
	{
		descriptions.Insert(Describe(s,e));
		before.Insert(ValueOf(s,e,false));
		array<string> ids = {};
		if (FCR_Edit.ValidUID(e.key)) ids.Insert(e.key);
		else
		{
			foreach (flabbyStaffChatRolesConfigPlayer p : s.config.GetPlayers())
			{
				if (p.m_aRoles.IsEmpty()) continue;
				if ((e.action=="role" || e.action=="delete") && !p.m_aRoles.Contains(e.key)) continue;
				ids.Insert(p.m_sBohemiaIdentifier);
			}
		}
		array<string> people = {};
		foreach (string id : ids)
		{
			if (!affected.Contains(id)) affected.Insert(id);
			people.Insert(s.Display(id));
		}
		effects.Insert(string.Format("%1 affected   %2",people.Count(),string.Join(", ",people,true)));
	}

	// Replay two independent snapshots so a later use of the same role name
	// cannot silently redirect an assignment to another role after undo.
	FCR_State Replay(array<ref FCR_Edit> edits, int omit, bool rebuild)
	{
		FCR_State full = FCR_State.FCR_Parse(original);
		FCR_State draft = FCR_State.FCR_Parse(original);
		remove.Clear();
		if (rebuild)
		{
			descriptions.Clear();
			before.Clear();
			after.Clear();
			effects.Clear();
			affected.Clear();
		}
		for (int i = 0; i < edits.Count(); i++)
		{
			FCR_Edit e = edits[i];
			string target = e.key;
			if (e.action=="assign" || e.action=="unassign") target = e.value;
			bool skip = i==omit;
			if (full.Role(target) && (!draft.Role(target) || full.Role(target).roleId != draft.Role(target).roleId)) skip=true;
			e.Execute(full,full.admin);
			bool created = e.action=="role" && e.key.IsEmpty();
			if (created) full.Role(e.value).roleId = -i-1;
			if (rebuild) Track(draft,e);
			if (skip || !e.Execute(draft,draft.admin).IsEmpty())
			{
				remove.Insert(i);
				continue;
			}
			if (created) draft.Role(e.value).roleId = -i-1;
			if (rebuild) after.Insert(ValueOf(draft,e,true));
		}
		return draft;
	}
}
