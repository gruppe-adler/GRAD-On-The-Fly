//------------------------------------------------------------------------------------------------
//! Items carrying a GRAD_PlacementOverrideComponent are placed instantly (no placing animation) and
//! can be rotated while the preview is shown. Everything else keeps the vanilla behaviour.
modded class SCR_ItemPlacementComponent
{
	protected const float GRAD_ROTATION_STEP = 5;

	protected float m_fPlacementRotation;
	protected bool m_bPlacementOverrideEnabled;
	protected IEntity m_HiddenItem;

	//------------------------------------------------------------------------------------------------
	override protected void StartPlaceItem()
	{
		if (!m_bPlacementOverrideEnabled)
		{
			super.StartPlaceItem();
			return;
		}

		if (!m_PlacedItem || !m_PlaceableItem)
			return;

		if (m_eCantPlaceReason > 0)
		{
			SCR_NotificationsComponent.SendLocal(m_eCantPlaceReason);
			return;
		}

		// skip the item usage animation and go straight to the result
		OnPlacingEnded(m_PlacedItem, true, null);
		DisablePreview();
	}

	//------------------------------------------------------------------------------------------------
	//! Vanilla derives the item orientation from the right vector of the camera, and the position from
	//! its forward vector. Turning only the right vector rotates the item, and keeps the vanilla
	//! validation (which then runs against the rotated item).
	override void UseXYZPlacement(IEntity owner, float maxPlacementDistance, vector cameraMat[4])
	{
		if (!m_bPlacementOverrideEnabled)
		{
			super.UseXYZPlacement(owner, maxPlacementDistance, cameraMat);
			return;
		}

		vector rotatedMat[4];
		Math3D.MatrixCopy(cameraMat, rotatedMat);

		float sin = Math.Sin(m_fPlacementRotation * Math.DEG2RAD);
		float cos = Math.Cos(m_fPlacementRotation * Math.DEG2RAD);
		vector right = cameraMat[0];
		rotatedMat[0] = Vector(right[0] * cos + right[2] * sin, right[1], right[2] * cos - right[0] * sin);

		super.UseXYZPlacement(owner, maxPlacementDistance, rotatedMat);
	}

	//------------------------------------------------------------------------------------------------
	override protected void EnablePreview(IEntity weapon)
	{
		GRAD_DisableOverride();

		GRAD_PlacementOverrideComponent overrideComponent = GRAD_PlacementOverrideComponent.Cast(weapon.FindComponent(GRAD_PlacementOverrideComponent));
		if (overrideComponent && overrideComponent.GetOverrideVanillaPlacement())
			GRAD_EnableOverride(weapon);

		super.EnablePreview(weapon);
	}

	//------------------------------------------------------------------------------------------------
	override void DisablePreview()
	{
		GRAD_DisableOverride();
		super.DisablePreview();
	}

	//------------------------------------------------------------------------------------------------
	protected void GRAD_EnableOverride(IEntity item)
	{
		m_bPlacementOverrideEnabled = true;

		// the item is far too big to be shown in the hands of the character
		m_HiddenItem = item;
		m_HiddenItem.ClearFlags(EntityFlags.VISIBLE);

		InputManager inputManager = GetGame().GetInputManager();
		if (!inputManager)
			return;

		inputManager.AddActionListener("RotateLeft", EActionTrigger.DOWN, RotateLeft);
		inputManager.AddActionListener("RotateRight", EActionTrigger.DOWN, RotateRight);
		inputManager.ActivateContext("RotatePreviewContext", 3600000);
	}

	//------------------------------------------------------------------------------------------------
	protected void GRAD_DisableOverride()
	{
		if (!m_bPlacementOverrideEnabled)
			return;

		m_bPlacementOverrideEnabled = false;

		// the item may already be deleted at this point
		if (m_HiddenItem)
			m_HiddenItem.SetFlags(EntityFlags.VISIBLE);

		m_HiddenItem = null;

		InputManager inputManager = GetGame().GetInputManager();
		if (!inputManager)
			return;

		inputManager.ActivateContext("RotatePreviewContext", 0);
		inputManager.RemoveActionListener("RotateLeft", EActionTrigger.DOWN, RotateLeft);
		inputManager.RemoveActionListener("RotateRight", EActionTrigger.DOWN, RotateRight);
	}

	//------------------------------------------------------------------------------------------------
	protected void RotateLeft()
	{
		m_fPlacementRotation += GRAD_ROTATION_STEP;
	}

	//------------------------------------------------------------------------------------------------
	protected void RotateRight()
	{
		m_fPlacementRotation -= GRAD_ROTATION_STEP;
	}
}
