class FCR_Roles
{
	static bool HasAssignments(FCR_State state)
	{
		foreach (flabbyStaffChatRolesConfigPlayer player : state.config.GetPlayers())
		{
			if (!player.m_aRoles.IsEmpty()) return true;
		}
		return false;
	}

	static bool RequiresAdminReload(FCR_State live, FCR_State next)
	{
		if (!live.config.GetRoles().IsEmpty() && next.config.GetRoles().IsEmpty()) return true;
		if (!live.config.GetPlayers().IsEmpty() && next.config.GetPlayers().IsEmpty()) return true;
		return HasAssignments(live) && !HasAssignments(next);
	}

	static bool ValidName(string name)
	{
		return !name.IsEmpty() && name.Length() <= 64 && name.Trim() == name && !name.Contains("|") && !name.Contains("\n") && !name.Contains("\r") && !name.Contains("<") && !name.Contains(">");
	}

	static string Change(FCR_State s, FCR_Edit edit)
	{
		flabbyStaffChatRolesConfigRole role = s.Role(edit.key);
		if (!role && (edit.action != "role" || !edit.key.IsEmpty())) return "Unknown role";
		bool remove = edit.action == "delete";
		if (edit.action == "color")
		{
			if (!FCR_Color.Valid(edit.extra)) return "Invalid RGBA";
			role.m_sColor = edit.extra;
			return "";
		}
		if (!remove)
		{
			if (!ValidName(edit.value)) return "Invalid role name";
			if (edit.key != edit.value && s.Role(edit.value)) return "Duplicate role";
			if (edit.action == "role")
			{
				if (!FCR_Color.Number(edit.priority, 999999999)) return "Enter a nonnegative priority";
				if (!edit.extra.IsEmpty() && !FCR_Color.Valid(edit.extra)) return "Invalid RGBA";
				if (!role)
				{
					role = new flabbyStaffChatRolesConfigRole();
					s.config.AddRole(role);
				}
				role.m_iPriority = edit.priority.ToInt();
				role.m_sColor = edit.extra;
			}
			role.m_sName = edit.value;
		}
		else s.config.RemoveRole(role);

		if (!edit.key.IsEmpty())
		{
			foreach (flabbyStaffChatRolesConfigPlayer p : s.config.GetPlayers())
			{
				int idx = p.m_aRoles.Find(edit.key);
				if (idx < 0) continue;
				if (remove) p.m_aRoles.RemoveOrdered(idx);
				else p.m_aRoles[idx] = edit.value;
			}
		}
		return "";
	}

	static bool Valid(FCR_State s)
	{
		if (!s || !s.config || !s.config.GetRoles() || !s.config.GetPlayers() || !s.managers) return false;
		array<string> seen = {};
		foreach (flabbyStaffChatRolesConfigRole role : s.config.GetRoles())
		{
			if (!role || role.roleId < 0 || (role.roleId && s.ById(role.roleId) != role) || !ValidName(role.m_sName) || seen.Contains(role.m_sName) || role.m_iPriority < 0) return false;
			if (!role.m_sColor.IsEmpty() && !FCR_Color.Valid(role.m_sColor)) return false;
			seen.Insert(role.m_sName);
		}
		seen.Clear();
		foreach (flabbyStaffChatRolesConfigPlayer p : s.config.GetPlayers())
		{
			if (!p || !p.m_aRoles || !FCR_Edit.ValidUID(p.m_sBohemiaIdentifier) || seen.Contains(p.m_sBohemiaIdentifier)) return false;
			seen.Insert(p.m_sBohemiaIdentifier);
			array<string> assigned = {};
			foreach (string name : p.m_aRoles)
			{
				if (!s.Role(name) || assigned.Contains(name)) return false;
				assigned.Insert(name);
			}
		}
		foreach (string id : s.managers)
			if (!FCR_Edit.ValidUID(id)) return false;
		return true;
	}
}
