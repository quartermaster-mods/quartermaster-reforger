//! Turns a 3D figure in an ItemPreviewWidget (locker menu, role manager): right stick (MenuScrollHorizontal,
//! chimeraInputCommon.conf:4949) or a mouse drag on the figure. Done as the inventory does it
//! (SCR_InventoryCharacterWidgetHelper.c): the mouse handler sits on the workspace and checks the figure's screen
//! rectangle (a handler on the preview widget got no events, Ben's test 10 December 2026), the turn goes into the
//! character's preview attributes (RotateItemCamera, :141); without attributes the preview entity's yaw turns.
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

		m_Drag = new QM_FigureDrag(figure);
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (workspace)
			workspace.AddHandler(m_Drag);
	}

	//------------------------------------------------------------------------------------------------
	//! The figure now shown. \return its preview attributes for SetPreviewItem (null: the prefab's default)
	PreviewRenderAttributes SetEntity(IEntity entity)
	{
		m_Entity = entity;
		m_Attributes = null;
		if (!entity)
			return null;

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

		InputManager input = GetGame().GetInputManager();
		float turn;
		if (!input.IsUsingMouseAndKeyboard())
			turn = input.GetActionValue("MenuScrollHorizontal") * TURN_STICK * tDelta;

		if (m_Drag)
			turn += m_Drag.TakeDeltaX() * TURN_MOUSE;

		if (turn == 0)
			return;

		if (!m_bLoggedInput)
		{
			m_bLoggedInput = true;
			QM_Log.Info("UI", "QM_Figure_Turn", string.Format("turn input %1 degrees, attributes %2", turn, m_Attributes != null));
		}

		if (m_Attributes)
		{
			m_Attributes.RotateItemCamera(Vector(0, turn, 0), Vector(-30, -180, 0), Vector(0, 180, 0));
		}
		else
		{
			m_fYaw += turn;
			m_Entity.SetYawPitchRoll(Vector(m_fYaw, 0, 0));
		}

		ChimeraWorld world = GetGame().GetWorld();
		ItemPreviewManagerEntity manager = world.GetItemPreviewManager();
		if (manager)
			manager.SetPreviewItem(m_wFigure, m_Entity, m_Attributes, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Dialog closed: facing front again, the mouse handler leaves the workspace
	void Close()
	{
		Reset();
		if (m_Drag)
			m_Drag.Detach();

		m_Drag = null;
	}

	//------------------------------------------------------------------------------------------------
	//! Back to facing front (as SCR_InventoryMenuUI.c:2891 resets the attributes, which belong to the soldier prefab)
	void Reset()
	{
		if (m_Attributes)
			m_Attributes.RotateItemCamera(vector.Zero, vector.Zero, vector.Zero);
		else if (m_Entity && m_fYaw != 0)
			m_Entity.SetYawPitchRoll(vector.Zero);

		m_fYaw = 0;
	}
}

//! Mouse drag on a figure: horizontal movement while the left button is held, started inside the figure's rectangle
class QM_FigureDrag : ScriptedWidgetEventHandler
{
	protected Widget m_wFigure;
	protected bool m_bDragging;
	protected int m_iLastX;

	//------------------------------------------------------------------------------------------------
	void QM_FigureDrag(Widget figure)
	{
		m_wFigure = figure;
	}

	//------------------------------------------------------------------------------------------------
	//! Off the workspace (dialog closed)
	void Detach()
	{
		WorkspaceWidget workspace = GetGame().GetWorkspace();
		if (workspace)
			workspace.RemoveHandler(this);

		m_bDragging = false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseButtonDown(Widget w, int x, int y, int button)
	{
		if (button != 0 || !m_wFigure || !m_wFigure.IsVisible())
			return false;

		float posX, posY, sizeX, sizeY;
		m_wFigure.GetScreenPos(posX, posY);
		m_wFigure.GetScreenSize(sizeX, sizeY);
		if (x < posX || x > posX + sizeX || y < posY || y > posY + sizeY)
			return false;

		m_bDragging = true;
		m_iLastX = x;
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool OnMouseButtonUp(Widget w, int x, int y, int button)
	{
		if (button == 0)
			m_bDragging = false;

		return false;
	}

	//------------------------------------------------------------------------------------------------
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
