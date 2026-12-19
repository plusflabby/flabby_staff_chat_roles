class flabby_staff_chat_roles_commands : ScrServerCommand
{
	override string GetKeyword() { return "cr"; }
	override bool IsServerSide() { return true; }
	override int RequiredRCONPermission() { return ERCONPermissions.PERMISSIONS_ADMIN; }
	override int RequiredChatPermission() { return 0; }

	override ref ScrServerCmdResult OnChatServerExecution(array<string> argv, int playerId)
	{
		bool admin;
		flabby_StaffChatRolesGameModeComponent gm = flabby_StaffChatRolesGameModeComponent.Get();
		if (!gm || !gm.Allowed(playerId, admin)) return Result("Access denied");
		if (argv.Count() == 1)
		{
			SCR_PlayerController pc = SCR_PlayerController.Cast(GetGame().GetPlayerManager().GetPlayerController(playerId));
			if (!pc) return Result("Player unavailable");
			pc.FCR_Send("open");
			return Result("");
		}
		return Execute(argv, admin, gm.Actor(playerId));
	}

	override ref ScrServerCmdResult OnChatClientExecution(array<string> argv, int playerId) { return Result(""); }
	override ref ScrServerCmdResult OnRCONExecution(array<string> argv) { return Execute(argv, true); }
	override ref ScrServerCmdResult OnUpdate() { return Result(""); }

	protected ref ScrServerCmdResult Result(string error)
	{
		if (!error.IsEmpty()) return ScrServerCmdResult(error, EServerCmdResultType.PARAMETERS);
		return ScrServerCmdResult("", EServerCmdResultType.OK);
	}

	protected ref ScrServerCmdResult Execute(array<string> a, bool admin, string actor = "RCON")
	{
		flabby_StaffChatRolesGameModeComponent gm = flabby_StaffChatRolesGameModeComponent.Get();
		if (!gm || !gm.store || !gm.store.active) return Result("Configuration unavailable");
		int n = a.Count();
		if (n == 2 && a[1] == "update") return Result(gm.Reload(admin,actor));
		if (n < 3) return Result("Missing arguments");
		FCR_Edit e;
		if (a[1] == "player")
		{
			if (n == 3 && a[2] == "clearall") e = FCR_Edit.Make("clearPlayers");
			if (n == 5 && a[2] == "add") e = FCR_Edit.Make("assign", a[4], a[3]);
			if (n == 5 && a[2] == "remove") e = FCR_Edit.Make("unassign", a[4], a[3]);
		}
		if (a[1] == "role")
		{
			if (n == 3 && a[2] == "clearall") e = FCR_Edit.Make("clearRoles");
			if (n == 4 && a[2] == "add") e = FCR_Edit.Make("role", "", a[3], "", "0");
			if (n == 4 && a[2] == "remove") e = FCR_Edit.Make("delete", a[3]);
			if (n == 6 && a[2] == "edit" && a[3] == "name") e = FCR_Edit.Make("rename", a[4], a[5]);
			if (n == 9 && a[2] == "edit" && a[3] == "color") e = FCR_Edit.Make("color", a[4], "", string.Format("%1 %2 %3 %4", a[5], a[6], a[7], a[8]));
		}
		if (!e) return Result("Invalid #cr command or arguments");
		array<ref FCR_Edit> edits = {e};
		return Result(gm.Apply(edits, gm.store.active.revision, admin,actor));
	}
}
