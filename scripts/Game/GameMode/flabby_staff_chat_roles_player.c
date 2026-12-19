class FCR_Edit : JsonApiStruct
{
	string action, key, value, extra, priority;

	void FCR_Edit()
	{
		RegV("action");
		RegV("key");
		RegV("value");
		RegV("extra");
		RegV("priority");
	}

	static FCR_Edit Make(string verb, string k = "", string v = "", string color = "", string rank = "")
	{
		FCR_Edit edit = new FCR_Edit();
		edit.action = verb;
		edit.key = k;
		edit.value = v;
		edit.extra = color;
		edit.priority = rank;
		return edit;
	}

	static bool ValidUID(string id)
	{
		if (id.Length() != 36) return false;
		string hex = "0123456789abcdefABCDEF";
		for (int i = 0; i < 36; i++)
		{
			string ch = id.Substring(i, 1);
			if (i == 8 || i == 13 || i == 18 || i == 23)
			{
				if (ch != "-") return false;
			}
			else if (hex.IndexOf(ch) < 0) return false;
		}
		return true;
	}

	string Execute(FCR_State s, bool admin)
	{
		flabbyStaffChatRolesConfigFile cfg = s.config;
		if (action == "assign" || action == "unassign")
		{
			if (!ValidUID(key) || !s.Role(value)) return "Check Bohemia ID and role";
			flabbyStaffChatRolesConfigPlayer p = s.Player(key);
			if (action == "unassign")
			{
				if (!p || !p.m_aRoles.Contains(value)) return "Role not assigned";
				p.m_aRoles.RemoveOrdered(p.m_aRoles.Find(value));
				return "";
			}
			if (!p)
			{
				p = new flabbyStaffChatRolesConfigPlayer();
				p.m_sBohemiaIdentifier = key;
				cfg.AddPlayer(p);
			}
			if (p.m_aRoles.Contains(value)) return "Already assigned";
			p.m_aRoles.Insert(value);
			return "";
		}
		if (action == "names" || action == "strict")
		{
			if (action == "names") cfg.m_bUpdatePlayerNamesOnConnections = !cfg.m_bUpdatePlayerNamesOnConnections;
			else cfg.m_bRequireNameAndGuidMatch = !cfg.m_bRequireNameAndGuidMatch;
			return "";
		}
		if (action == "role" || action == "delete" || action == "rename" || action == "color")
			return FCR_Roles.Change(s, this);
		if (!admin) return "Administrator required";
		switch (action)
		{
			case "forget":
				flabbyStaffChatRolesConfigPlayer former = s.Player(key);
				if (!s.archive.FindProfile(key) || (former && !former.m_aRoles.IsEmpty())) return "Only former profiles can be deleted";
				if (former) cfg.RemovePlayer(former);
				s.archive.Forget(key);
				break;
			case "clearPlayers": cfg.ClearPlayers(); break;
			case "clearRoles":
				cfg.ClearPlayers();
				cfg.ClearRoles();
				break;
			case "allow":
				if (!ValidUID(key) || s.managers.Contains(key)) return "Invalid or duplicate ID";
				s.managers.Insert(key);
				break;
			case "deny":
				if (!s.managers.RemoveItem(key)) return "Unknown manager";
				break;
			default: return "Unknown action";
		}
		return "";
	}
}
