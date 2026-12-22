[ComponentEditorProps(category: "Gruppe Adler/Replay", description: "Attach to characters. Shows their shots in the replay.")]
class GRAD_OTF_WeaponFireTrackerClass : ScriptComponentClass
{
}

//------------------------------------------------------------------------------------------------
class GRAD_OTF_WeaponFireTracker : ScriptComponent
{
	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		
		if (GetGame().InPlayMode() && Replication.IsServer())
			SetEventMask(owner, EntityEvent.INIT);
	}
	
	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		EventHandlerManagerComponent eventHandlerManager = EventHandlerManagerComponent.Cast(owner.FindComponent(EventHandlerManagerComponent));
		if (eventHandlerManager)
			eventHandlerManager.RegisterScriptHandler("OnProjectileShot", this, OnProjectileShot);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void OnProjectileShot(int playerID, BaseWeaponComponent weapon, IEntity entity)
	{
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (!replayManager || !weapon || !weapon.GetOwner())
			return;
		
		vector transform[4];
		weapon.GetOwner().GetWorldTransform(transform);
		replayManager.RecordShot(transform[3], transform[2]);
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		EventHandlerManagerComponent eventHandlerManager = EventHandlerManagerComponent.Cast(owner.FindComponent(EventHandlerManagerComponent));
		if (eventHandlerManager)
			eventHandlerManager.RemoveScriptHandler("OnProjectileShot", this, OnProjectileShot);
		
		super.OnDelete(owner);
	}
}
