modded class SCR_ChatMessageLineComponent
{
	override void SetMessage(notnull SCR_ChatMessage msg, notnull SCR_ChatMessageStyle style)
	{
		super.SetMessage(msg, style);
		SCR_ChatMessageGeneral general = SCR_ChatMessageGeneral.Cast(msg);
		flabby_StaffChatRolesGameModeComponent gm = flabby_StaffChatRolesGameModeComponent.Get();
		if (gm && general) gm.Decorate(general.m_iSenderId, m_Widgets.m_wMessageText);
	}
}
