//------------------------------------------------------------------------------------------------
//! Draws the current replay frame of GRAD_OTF_ReplayManager. Players and vehicles are image widgets, because
//! canvas images can't be rotated. Everything else is drawn on a canvas.
[BaseContainerProps()]
class GRAD_OTF_ReplayMapLayer : SCR_MapModuleBase
{
	protected static const ResourceName CANVAS_LAYOUT = "{67C1A0F3911C2B03}UI/OTF/OTF_ReplayCanvas.layout";
	
	protected static const float ICON_SIZE_PLAYER = 64;
	protected static const float ICON_SIZE_VEHICLE = 128;
	protected static const float ICON_FULL_SIZE_ZOOM = 5.24;	//!< px per meter, icons shrink below this
	protected static const float ICON_MIN_SCALE = 0.35;
	protected static const float DEAD_OPACITY = 0.35;
	
	protected static const int SHOT_COLOR = 0xFFFF0000;
	
	protected static const float SMOKE_RADIUS = 25;				// m
	protected static const float SMOKE_BUILD_UP = 4;			// s
	
	protected static const int HE_COLOR = 0xFFFF3020;
	protected static const float HE_RADIUS = 18;
	protected static const float HE_SECONDS = 1;				// real time
	
	protected static const int AT_COLOR = 0xFFFFD040;
	protected static const float AT_RADIUS = 22;
	protected static const float AT_SECONDS = 2;				// real time
	protected static const float AT_TRAIL = 0.25;				// part of the flight
	
	protected static const float BLAST_MIN_RADIUS = 4;
	protected static const float MIN_SCREEN_RADIUS = 12;		// px
	
	protected static const float BAR_MARGIN = 50;
	protected static const float BAR_TOP = 20;
	protected static const float BAR_HEIGHT = 25;
	
	protected Widget m_wCanvasRoot;
	protected CanvasWidget m_wCanvas;
	protected Widget m_wIconRoot;
	protected ref array<ref CanvasWidgetCommand> m_aCommands = {};
	protected ref map<string, ImageWidget> m_mIcons = new map<string, ImageWidget>();
	protected ref map<string, ResourceName> m_mIconTextures = new map<string, ResourceName>();
	protected ref set<string> m_UsedIcons = new set<string>();
	
	//------------------------------------------------------------------------------------------------
	override void OnMapOpen(MapConfiguration config)
	{
		super.OnMapOpen(config);
		
		Widget mapRoot = m_MapEntity.GetMapMenuRoot();
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		
		m_wCanvasRoot = workspace.CreateWidgets(CANVAS_LAYOUT, mapRoot);
		if (m_wCanvasRoot)
		{
			m_wCanvasRoot.SetFlags(WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR);
			m_wCanvas = CanvasWidget.Cast(m_wCanvasRoot.FindAnyWidget("Canvas"));
		}
		
		m_wIconRoot = workspace.CreateWidget(WidgetType.FrameWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR, Color.White, 60, mapRoot);
		FrameSlot.SetAnchorMin(m_wIconRoot, 0, 0);
		FrameSlot.SetAnchorMax(m_wIconRoot, 1, 1);
		FrameSlot.SetOffsets(m_wIconRoot, 0, 0, 0, 0);
	}
	
	//------------------------------------------------------------------------------------------------
	override void OnMapClose(MapConfiguration config)
	{
		super.OnMapClose(config);
		
		if (m_wCanvasRoot)
			m_wCanvasRoot.RemoveFromHierarchy();
		
		if (m_wIconRoot)
			m_wIconRoot.RemoveFromHierarchy();
		
		m_mIcons.Clear();
		m_mIconTextures.Clear();
	}
	
	//------------------------------------------------------------------------------------------------
	override void Update(float timeSlice)
	{
		if (!m_wCanvas || !m_wIconRoot)
			return;
		
		m_aCommands.Clear();
		m_UsedIcons.Clear();
		
		GRAD_OTF_ReplayManager replayManager = GRAD_OTF_ReplayManager.GetInstance();
		GRAD_OTF_ReplayFrame frame;
		if (replayManager)
			frame = replayManager.GetCurrentFrame();
		
		if (frame)
		{
			DrawVehicles(frame);
			DrawPlayers(frame);
			
			foreach (GRAD_OTF_ShotSnapshot shot : frame.m_aShots)
			{
				DrawWorldLine(shot.m_vFrom, shot.m_vTo, 2, SHOT_COLOR);
			}
			
			DrawExplosives(replayManager.GetData(), replayManager.GetPlaybackTime());
			DrawProgressBar(replayManager.GetData(), replayManager.GetPlaybackTime());
		}
		
		foreach (string key, ImageWidget icon : m_mIcons)
		{
			if (icon)
				icon.SetVisible(m_UsedIcons.Contains(key));
		}
		
		m_wCanvas.SetDrawCommands(m_aCommands);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawVehicles(GRAD_OTF_ReplayFrame frame)
	{
		foreach (GRAD_OTF_VehicleSnapshot vehicle : frame.m_aVehicles)
		{
			ResourceName texture = GRAD_OTF_ReplayIcons.GetVehicleIcon(vehicle.m_sPrefab, vehicle.m_sSide);
			DrawIcon("V" + vehicle.m_VehicleId.ToString(), texture, vehicle.m_vPosition, vehicle.m_fYaw, ICON_SIZE_VEHICLE, 1);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawPlayers(GRAD_OTF_ReplayFrame frame)
	{
		foreach (GRAD_OTF_PlayerSnapshot player : frame.m_aPlayers)
		{
			// the icon of the vehicle has the colour of its occupants
			if (player.m_VehicleId.IsValid() || player.m_sSide == GRAD_OTF_Utils.SIDE_NONE)
				continue;
			
			float opacity = 1;
			if (!player.m_bAlive)
				opacity = DEAD_OPACITY;
			
			ResourceName texture = GRAD_OTF_ReplayIcons.GetRoleIcon(player.m_sRole, player.m_sSide);
			DrawIcon("P" + player.m_iPlayerId.ToString(), texture, player.m_vPosition, player.m_fYaw, ICON_SIZE_PLAYER, opacity);
		}
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawIcon(string key, ResourceName texture, vector position, float yaw, float size, float opacity)
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		
		ImageWidget icon;
		if (!m_mIcons.Find(key, icon))
		{
			icon = ImageWidget.Cast(workspace.CreateWidget(WidgetType.ImageWidgetTypeID, WidgetFlags.VISIBLE | WidgetFlags.BLEND | WidgetFlags.STRETCH | WidgetFlags.NOFOCUS | WidgetFlags.IGNORE_CURSOR, Color.White, 0, m_wIconRoot));
			if (!icon)
				return;
			
			FrameSlot.SetAlignment(icon, 0.5, 0.5);
			m_mIcons.Set(key, icon);
		}
		
		if (m_mIconTextures.Get(key) != texture)
		{
			icon.LoadImageTexture(0, texture);
			m_mIconTextures.Set(key, texture);
		}
		
		float x, y;
		m_MapEntity.WorldToScreen(position[0], position[2], x, y, true);
		FrameSlot.SetPos(icon, workspace.DPIUnscale(x), workspace.DPIUnscale(y));
		
		float scale = Math.Clamp(Math.Sqrt(m_MapEntity.GetCurrentZoom() / ICON_FULL_SIZE_ZOOM), ICON_MIN_SCALE, 1);
		size = workspace.DPIUnscale(size * scale);
		FrameSlot.SetSize(icon, size, size);
		
		icon.SetRotation(yaw);
		icon.SetOpacity(opacity);
		m_UsedIcons.Insert(key);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawExplosives(GRAD_OTF_ReplayData data, float playbackTime)
	{
		foreach (GRAD_OTF_ExplosiveEvent explosive : data.m_aExplosives)
		{
			float start = explosive.m_fStartTime - data.m_fStartTime;
			float end = explosive.m_fEndTime - data.m_fStartTime;
			if (playbackTime < start)
				continue;
			
			switch (explosive.m_eKind)
			{
				case GRAD_OTF_EExplosiveKind.SMOKE:
					if (playbackTime < end)
						DrawSmoke(explosive, playbackTime - start, end - start);
					break;
				
				case GRAD_OTF_EExplosiveKind.HE:
					DrawBlast(explosive.m_vPosition, HE_RADIUS, HE_COLOR, (playbackTime - start) / (HE_SECONDS * data.m_fSpeed));
					break;
				
				case GRAD_OTF_EExplosiveKind.AT:
					if (playbackTime < end)
						DrawRocket(explosive, (playbackTime - start) / (end - start));
					else
						DrawBlast(explosive.m_vEndPosition, AT_RADIUS, AT_COLOR, (playbackTime - end) / (AT_SECONDS * data.m_fSpeed));
					break;
			}
		}
	}
	
	//------------------------------------------------------------------------------------------------
	//! Grows, stays, and thins out in the second half
	protected void DrawSmoke(GRAD_OTF_ExplosiveEvent explosive, float age, float duration)
	{
		float radius = SMOKE_RADIUS * (0.35 + 0.65 * Math.Clamp(age / SMOKE_BUILD_UP, 0, 1));
		float alpha = Math.Clamp(2 - 2 * age / duration, 0, 1);
		
		DrawDisc(explosive.m_vPosition, radius, SetAlpha(explosive.m_iColor, 0.18 * alpha));
		DrawRing(explosive.m_vPosition, radius, 2, SetAlpha(explosive.m_iColor, 0.7 * alpha));
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawRocket(GRAD_OTF_ExplosiveEvent explosive, float progress)
	{
		vector position = vector.Lerp(explosive.m_vPosition, explosive.m_vEndPosition, progress);
		vector trailStart = vector.Lerp(explosive.m_vPosition, explosive.m_vEndPosition, Math.Max(0, progress - AT_TRAIL));
		
		DrawWorldLine(trailStart, position, 2, SetAlpha(AT_COLOR, 0.55));
		DrawDisc(position, BLAST_MIN_RADIUS, AT_COLOR);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Expands fast, contracts a bit and fades out
	protected void DrawBlast(vector position, float maxRadius, int color, float progress)
	{
		if (progress >= 1)
			return;
		
		float scale;
		if (progress < 0.3)
			scale = 1 - Math.Pow(1 - progress / 0.3, 2);
		else
			scale = 1 - 0.45 * Math.Pow((progress - 0.3) / 0.7, 2);
		
		float radius = BLAST_MIN_RADIUS + (maxRadius - BLAST_MIN_RADIUS) * scale;
		float alpha = Math.Clamp((1 - progress) / 0.45, 0, 1);
		
		DrawRing(position, radius, 3, SetAlpha(color, alpha));
		DrawDisc(position, radius * 0.45, SetAlpha(color, 0.55 * alpha));
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawProgressBar(GRAD_OTF_ReplayData data, float playbackTime)
	{
		if (data.m_fDuration <= 0)
			return;
		
		float width, height;
		m_wCanvasRoot.GetScreenSize(width, height);
		float right = width - BAR_MARGIN;
		float progress = Math.Clamp(playbackTime / data.m_fDuration, 0, 1);
		
		DrawBar(BAR_MARGIN, right, 0xCC1A1A1A);
		DrawBar(BAR_MARGIN, BAR_MARGIN + (right - BAR_MARGIN) * progress, 0xFFD18D1F);
		
		TextDrawCommand text = new TextDrawCommand();
		text.m_sText = string.Format("%1 / %2   (x%3)", FormatTime(playbackTime), FormatTime(data.m_fDuration), Math.Round(data.m_fSpeed));
		text.m_Position = Vector(BAR_MARGIN + 10, BAR_TOP + 3, 0);
		text.m_fSize = 18;
		text.m_iColor = 0xFFFFFFFF;
		m_aCommands.Insert(text);
	}
	
	//------------------------------------------------------------------------------------------------
	protected string FormatTime(float seconds)
	{
		int total = seconds;
		return string.Format("%1:%2", (total / 60).ToString(2), (total % 60).ToString(2));
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawBar(float left, float right, int color)
	{
		PolygonDrawCommand command = new PolygonDrawCommand();
		command.m_iColor = color;
		command.m_Vertices = {left, BAR_TOP, right, BAR_TOP, right, BAR_TOP + BAR_HEIGHT, left, BAR_TOP + BAR_HEIGHT};
		m_aCommands.Insert(command);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawWorldLine(vector from, vector to, float width, int color)
	{
		float x1, y1, x2, y2;
		m_MapEntity.WorldToScreen(from[0], from[2], x1, y1, true);
		m_MapEntity.WorldToScreen(to[0], to[2], x2, y2, true);
		
		LineDrawCommand command = new LineDrawCommand();
		command.m_iColor = color;
		command.m_fWidth = width;
		command.m_Vertices = {x1, y1, x2, y2};
		m_aCommands.Insert(command);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawDisc(vector center, float radius, int color)
	{
		PolygonDrawCommand command = new PolygonDrawCommand();
		command.m_iColor = color;
		command.m_Vertices = GetCircle(center, radius);
		m_aCommands.Insert(command);
	}
	
	//------------------------------------------------------------------------------------------------
	protected void DrawRing(vector center, float radius, float width, int color)
	{
		LineDrawCommand command = new LineDrawCommand();
		command.m_iColor = color;
		command.m_fWidth = width;
		command.m_Vertices = GetCircle(center, radius);
		command.m_bShouldEnclose = true;
		m_aCommands.Insert(command);
	}
	
	//------------------------------------------------------------------------------------------------
	//! Screen coordinates of a circle with a radius in meters
	protected array<float> GetCircle(vector center, float radius)
	{
		float x, y;
		m_MapEntity.WorldToScreen(center[0], center[2], x, y, true);
		
		array<float> vertices = {};
		m_wCanvas.TessellateCircle(Vector(x, y, 0), Math.Max(radius * m_MapEntity.GetCurrentZoom(), MIN_SCREEN_RADIUS), 32, vertices);
		return vertices;
	}
	
	//------------------------------------------------------------------------------------------------
	protected int SetAlpha(int argb, float alpha)
	{
		int value = Math.Round(Math.Clamp(alpha, 0, 1) * 255);
		return (value << 24) | (argb & 0x00FFFFFF);
	}
}
