class FCR_Visit : JsonApiStruct
{
	string uid, display;
	int firstSeen, lastSeen;

	void FCR_Visit()
	{
		RegV("uid");
		RegV("display");
		RegV("firstSeen");
		RegV("lastSeen");
	}
}

class FCR_Record : JsonApiStruct
{
	string subject, actor, detail;
	int stamp;

	void FCR_Record()
	{
		RegV("subject");
		RegV("actor");
		RegV("detail");
		RegV("stamp");
	}
}

class FCR_Archive : JsonApiStruct
{
	ref array<ref FCR_Visit> profiles = {};
	ref array<ref FCR_Record> events = {};
	int serial;

	void FCR_Archive()
	{
		RegV("profiles");
		RegV("events");
		RegV("serial");
	}

	FCR_Visit FindProfile(string uid)
	{
		foreach (FCR_Visit p : profiles)
			if (p.uid == uid) return p;
		return null;
	}

	FCR_Visit Ensure(string uid, string display)
	{
		FCR_Visit p = FindProfile(uid);
		if (!p)
		{
			p = new FCR_Visit();
			p.uid = uid;
			profiles.Insert(p);
		}
		if (!display.IsEmpty()) p.display = display;
		return p;
	}

	void Record(string subject, string actor, string detail)
	{
		FCR_Record item = new FCR_Record();
		item.subject = subject;
		item.actor = actor;
		item.detail = detail;
		item.stamp = System.GetUnixTime();
		events.Insert(item);
	}

	void Forget(string id)
	{
		profiles.RemoveItem(FindProfile(id));
		for (int i = events.Count()-1; i >= 0; i--)
			if (events[i].subject == id) events.RemoveOrdered(i);
	}

	void Identify(FCR_State s)
	{
		foreach (flabbyStaffChatRolesConfigRole r : s.config.GetRoles())
			serial = Math.Max(serial,r.roleId);
		foreach (flabbyStaffChatRolesConfigRole role : s.config.GetRoles())
		{
			if (role.roleId) continue;
			serial++;
			role.roleId = serial;
		}
		foreach (flabbyStaffChatRolesConfigPlayer p : s.config.GetPlayers())
			if (!p.m_aRoles.IsEmpty() && !FindProfile(p.m_sBohemiaIdentifier)) Ensure(p.m_sBohemiaIdentifier,p.m_sName);
	}

	static string Summary(flabbyStaffChatRolesConfigRole r)
	{
		if (!r) return "None";
		return string.Format("%1  /  %2  /  %3",r.m_sName,r.m_iPriority,r.m_sColor);
	}

	static bool Assigned(FCR_State s, string id, int roleId)
	{
		flabbyStaffChatRolesConfigPlayer p = s.Player(id);
		if (!p) return false;
		foreach (string name : p.m_aRoles)
			if (s.Role(name).roleId == roleId) return true;
		return false;
	}

	void Compare(FCR_State before, FCR_State after, string actor)
	{
		Identify(after);
		foreach (flabbyStaffChatRolesConfigRole role : after.config.GetRoles())
		{
			flabbyStaffChatRolesConfigRole old = before.ById(role.roleId);
			string subject = "role-" + role.roleId;
			if (!old) Record(subject,actor,"Created " + Summary(role));
			else if (Summary(old) != Summary(role)) Record(subject,actor,Summary(old)+" -> "+Summary(role));
		}
		foreach (flabbyStaffChatRolesConfigRole removed : before.config.GetRoles())
			if (!after.ById(removed.roleId)) Record("role-"+removed.roleId,actor,"Deleted "+removed.m_sName);
		foreach (flabbyStaffChatRolesConfigPlayer p : before.config.GetPlayers())
		{
			foreach (string prev : p.m_aRoles)
				if (FindProfile(p.m_sBohemiaIdentifier) && !Assigned(after,p.m_sBohemiaIdentifier,before.Role(prev).roleId))
					Record(p.m_sBohemiaIdentifier,actor,"Removed "+prev);
		}
		foreach (flabbyStaffChatRolesConfigPlayer player : after.config.GetPlayers())
		{
			foreach (string name : player.m_aRoles)
				if (!Assigned(before,player.m_sBohemiaIdentifier,after.Role(name).roleId))
					Record(player.m_sBohemiaIdentifier,actor,"Assigned "+name);
		}
	}
}
