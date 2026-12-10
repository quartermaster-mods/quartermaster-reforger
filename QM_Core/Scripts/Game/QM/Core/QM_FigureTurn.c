//! Turns a 3D figure in an ItemPreviewWidget (locker menu, role manager): right stick (MenuScrollHorizontal,
//! chimeraInputCommon.conf:4949) or a mouse drag on the figure. Turns the local preview entity itself (its yaw):
//! turning the inventory preview attributes (SCR_InventoryCharacterWidgetHelper.c:141) showed no effect in the
//! locker menu (Ben's test, 10 December 2026).
class QM_FigureTurn
{
	//! Degrees per second at full stick, degrees per pixel of mouse drag
	protected static const float TURN_STICK = 180;
	protected static const float TURN_MOUSE = 0.6;

	protected ItemPreviewWidget m_wFigure;
	protected IEntity m_Entity;
	protected PreviewRenderAttributes m_Attributes;
	protected ref QM_FigureDrag m_Drag;
	protected float m_fYaw;
	protected bool m_bLoggedInput;

	//------------------------------------------------------------------------------------------------
	void Attach(ItemPreviewWidget figure)
	{
		m_wFigure = figure;
		if (!figure)
			return;

		m_Drag = new QM_FigureDrag();
		figure.AddHandler(m_Drag);
	}

	//------------------------------------------------------------------------------------------------
	//! The figure now shown. \return its preview attributes for SetPreviewItem (null: the prefab's default)
	PreviewRenderAttributes SetEntity(IEntity entity)
	{
		m_Entity = entity;
		m_Attributes = null;
		if (!entity)
			return null;

		entity.SetYawPitchRoll(Vector(m_fYaw, 0, 0));

		SCR_CharacterInventoryStorageComponent storage = SCR_CharacterInventoryStorageComponent.Cast(entity.FindComponent(SCR_CharacterInventoryStorageComponent));
		if (storage && storage.GetAttributes())
			m_Attributes = PreviewRenderAttributes.Cast(storage.GetAttributes().FindAttribute(SCR_CharacterInventoryPreviewAttributes));

		return m_Attributes;
	}

	//------------------------------------------------------------------------------------------------
	//! Every frame of the dialog
	void Update(float tDelta)
	{
		if (!m_Entity || !m_wFigure)
			return;

		float turn = GetGame().GetInputManager().GetActionValue("MenuScrollHorizontal") * TURN_STICK * tDelta;
		if (m_Drag)
			turn += m_Drag.TakeDeltaX() * TURN_MOUSE;

		if (turn == 0)
			return;

		if (!m_bLoggedInput)
		{
			m_bLoggedInput = true;
			QM_Log.Info("UI", "QM_Figure_Turn", string.Format("turn input %1 degrees, attributes %2", turn, m_Attributes != null));
		}

		m_fYaw += turn;
		m_Entity.SetYawPitchRoll(Vector(m_fYaw, 0, 0));
		ChimeraWorld world = GetGame().GetWorld();
		ItemPreviewManagerEntity manager = world.GetItemPreviewManager();
		if (manager)
			manager.SetPreviewItem(m_wFigure, m_Entity, m_Attributes, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Back to facing front (on close and when another soldier is shown)
	void Reset()
	{
		m_fYaw = 0;
		if (m_Entity)
			m_Entity.SetYawPitchRoll(vector.Zero);
	}
}

//! Mouse drag on a figure: horizontal movement while the left button is held
class QM_FigureDrag : ScriptedWidgetEventHandler
{
	protected bool m_bDragging;
	protected int m_iLastX;

	//------------------------------------------------------------------------------------------------
	override bool OnMouseButtonDown(Widget w, int x, int y, int button)
	{
		if (button != 0)
			return false;

		m_bDragging = true;
		m_iLastX = x;
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseButtonUp(Widget w, int x, int y, int button)
	{
		if (button == 0)
			m_bDragging = false;

		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseLeave(Widget w, Widget enterW, int x, int y)
	{
		m_bDragging = false;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	//! Pixels moved since the last call while dragging
	int TakeDeltaX()
	{
		if (!m_bDragging)
			return 0;

		int x;
		int y;
		WidgetManager.GetMousePos(x, y);
		int delta = x - m_iLastX;
		m_iLastX = x;
		return delta;
	}
}
