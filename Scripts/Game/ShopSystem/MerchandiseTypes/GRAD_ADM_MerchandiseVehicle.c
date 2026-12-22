[BaseContainerProps()]
modded class ADM_MerchandiseVehicle: ADM_MerchandiseType
{
	protected static const int OTF_SPAWN_ATTEMPTS = 60;
	
	//------------------------------------------------------------------------------------------------
	//! Entity around which the purchase is spawned, null for the shop itself
	protected IEntity GetSpawnCenterEntity(ADM_ShopBaseComponent shop)
	{
		GRAD_OnTheFlyManager otfManager = GRAD_OnTheFlyManager.GetInstance();
		if (!otfManager)
			return null;
		
		return otfManager.GetBluforVehicleSpawn();
	}
	
	//------------------------------------------------------------------------------------------------
	//! Closest and furthest distance from the center in meters
	protected void GetSpawnRadius(out float radiusMin, out float radiusMax)
	{
		radiusMin = 5;
		radiusMax = 75;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Looks for a free position with a growing distance. If there is none the last one is returned, which
	//! CanRespawn then rejects.
	override EntitySpawnParams GetVehicleSpawnTransform(ADM_ShopBaseComponent shop)
	{
		EntitySpawnParams params = EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		
		if (m_SpawnPosition && !shop.IsInherited(ADM_PhysicalShopComponent))
		{
			m_SpawnPosition.Init(shop.GetOwner());
			m_SpawnPosition.GetModelTransform(params.Transform);
			params.Transform[3] = shop.GetOwner().CoordToParent(params.Transform[3]);
		}
		else
		{
			IEntity center = GetSpawnCenterEntity(shop);
			if (!center)
				center = shop.GetOwner();
			
			// position only: flag, barrel and cone may be tilted
			params.Transform[3] = center.GetOrigin();
		}
		
		vector centerPos = params.Transform[3];
		BaseWorld world = GetGame().GetWorld();
		
		float radiusMin, radiusMax;
		GetSpawnRadius(radiusMin, radiusMax);
		
		for (int attempt = 0; attempt < OTF_SPAWN_ATTEMPTS; attempt++)
		{
			float radius = radiusMin + (radiusMax - radiusMin) * attempt / OTF_SPAWN_ATTEMPTS;
			float angle = Math.RandomFloat(0, Math.PI2);
			
			vector position = centerPos + Vector(Math.Cos(angle) * radius, 0, Math.Sin(angle) * radius);
			position[1] = world.GetSurfaceY(position[0], position[2]);
			params.Transform[3] = position;
			
			if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(world, position))
				continue;
			
			if (ADM_Utils.IsSpawnPositionClean(m_sPrefab, params, {}))
				return params;
		}
		
		Print(string.Format("OTF - No free position within %1m for %2", radiusMax, m_sPrefab), LogLevel.WARNING);
		return params;
	}
	
	//------------------------------------------------------------------------------------------------
	//! Same as the original, but spawns on exactly the position that was checked. Searching a second time
	//! could end on an occupied one. The replay also needs to know about the bought vehicle.
	override bool Deliver(IEntity player, ADM_ShopBaseComponent shop, ADM_ShopMerchandise merchandise, int quantity = 1)
	{
		if (!Replication.IsServer())
			return false;
		
		EntitySpawnParams params = GetVehicleSpawnTransform(shop);
		if (!ADM_Utils.IsSpawnPositionClean(m_sPrefab, params, {}))
			return false;
		
		IEntity entity = GetGame().SpawnEntityPrefab(Resource.Load(m_sPrefab), shop.GetOwner().GetWorld(), params);
		if (!entity)
			return false;
		
		if (entity.GetPhysics())
			entity.GetPhysics().SetActive(ActiveState.ACTIVE);
		
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		if (replayManager)
			replayManager.RegisterVehicle(entity);
		
		return true;
	}
}

//------------------------------------------------------------------------------------------------
//! Emplacements like mortars: delivered assembled, right next to the shop
[BaseContainerProps()]
class GRAD_MerchandiseStaticWeapon : ADM_MerchandiseVehicle
{
	//------------------------------------------------------------------------------------------------
	override protected IEntity GetSpawnCenterEntity(ADM_ShopBaseComponent shop)
	{
		return shop.GetOwner();
	}
	
	//------------------------------------------------------------------------------------------------
	override protected void GetSpawnRadius(out float radiusMin, out float radiusMax)
	{
		radiusMin = 3;
		radiusMax = 20;
	}
}
