//------------------------------------------------------------------------------------------------
// GPS_HUD.c
// HUD do GPS construído 100% por script (WidgetType), sem depender de um
// arquivo .layout nem de GUIDs gerados pelo Workbench.
//
// Performance: só atualiza um TextWidget quando o texto realmente muda
// (TextWidget.GetText() é caro, por isso mantemos cache em strings).
//------------------------------------------------------------------------------------------------

class GPS_HUD
{
    protected Widget m_wRoot;
    protected TextWidget m_wTitle;
    protected TextWidget m_wCoords;
    protected TextWidget m_wGrid;
    protected TextWidget m_wTelemetry;
    protected TextWidget m_wStatus;

    protected string m_sLastCoords;
    protected string m_sLastGrid;
    protected string m_sLastTelemetry;
    protected string m_sLastStatus;

    protected bool m_bInfiniteAmmo;
    protected bool m_bDance;

    //------------------------------------------------------------------------------------------------
    bool IsCreated()
    {
        return m_wRoot != null;
    }

    //------------------------------------------------------------------------------------------------
    bool Create()
    {
        if (m_wRoot)
            return true;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return false;

        // Painel de fundo semitransparente (verde-escuro tático).
        m_wRoot = ws.CreateWidget(WidgetType.PanelWidgetTypeID, WidgetFlags.VISIBLE, new Color(0.02, 0.07, 0.05, 0.74), 0);
        if (!m_wRoot)
            return false;

        m_wRoot.SetName("GPS_HUD_Root");
        m_wRoot.SetZOrder(50);
        // Canto inferior direito (ancorado em 1,1 com posicao negativa), para
        // nao dividir a tela com o minimapa — o minimapa usa o canto inferior
        // esquerdo quando ligado pelo Numpad8.
        FrameSlot.SetAnchorMin(m_wRoot, 1, 1);
        FrameSlot.SetAnchorMax(m_wRoot, 1, 1);
        FrameSlot.SetPos(m_wRoot, -340 - 12, -138 - 12);
        FrameSlot.SetSize(m_wRoot, 340, 138);

        m_wTitle = CreateText(ws, m_wRoot, "GPS_Title", 10, 6, 320, 18, 13, new Color(0.49, 1.0, 0.70, 1.0));
        if (m_wTitle)
            m_wTitle.SetText("GPS TATICO  //  FIX 3D");

        m_wCoords = CreateText(ws, m_wRoot, "GPS_Coords", 10, 28, 320, 22, 16, new Color(0.90, 1.0, 0.90, 1.0));
        m_wGrid = CreateText(ws, m_wRoot, "GPS_Grid", 10, 54, 320, 18, 12, new Color(0.70, 0.90, 0.78, 1.0));
        m_wTelemetry = CreateText(ws, m_wRoot, "GPS_Telemetry", 10, 76, 320, 18, 12, new Color(0.70, 0.90, 0.78, 1.0));
        m_wStatus = CreateText(ws, m_wRoot, "GPS_Status", 10, 100, 320, 18, 11, new Color(0.55, 0.80, 0.62, 1.0));
        if (m_wStatus)
            m_wStatus.SetText("AGUARDANDO POSICAO...");

        return true;
    }

    //------------------------------------------------------------------------------------------------
    protected TextWidget CreateText(WorkspaceWidget ws, Widget parent, string name, float x, float y, float w, float h, int fontSize, Color color)
    {
        TextWidget t = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, color, 0, parent));
        if (!t)
            return null;

        t.SetName(name);
        FrameSlot.SetAnchorMin(t, 0, 0);
        FrameSlot.SetAnchorMax(t, 0, 0);
        FrameSlot.SetPos(t, x, y);
        FrameSlot.SetSize(t, w, h);
        t.SetExactFontSize(fontSize);
        t.SetBold(true);
        t.SetShadow(1, 0xFF000000, 0.8, 1, 1);
        return t;
    }

    //------------------------------------------------------------------------------------------------
    void SetVisible(bool visible)
    {
        if (m_wRoot)
            m_wRoot.SetVisible(visible);
    }

    //------------------------------------------------------------------------------------------------
    // Atualiza somente os campos que mudaram (dirty check).
    void Update(string coords, string grid, string telemetry, string status)
    {
        if (!m_wRoot)
            return;

        if (m_wCoords && coords != m_sLastCoords)
        {
            m_wCoords.SetText(coords);
            m_sLastCoords = coords;
        }

        if (m_wGrid && grid != m_sLastGrid)
        {
            m_wGrid.SetText(grid);
            m_sLastGrid = grid;
        }

        if (m_wTelemetry && telemetry != m_sLastTelemetry)
        {
            m_wTelemetry.SetText(telemetry);
            m_sLastTelemetry = telemetry;
        }

        if (m_wStatus && status != m_sLastStatus)
        {
            m_wStatus.SetText(status);
            m_sLastStatus = status;
        }
    }

    //------------------------------------------------------------------------------------------------
    // Indicador da munição infinita (Numpad7) no título do HUD.
    void SetInfiniteAmmo(bool enabled)
    {
        m_bInfiniteAmmo = enabled;
        RefreshTitle();
    }

    //------------------------------------------------------------------------------------------------
    // Indicador da dança dos soldados IA (Numpad9) no título do HUD.
    void SetDance(bool enabled)
    {
        m_bDance = enabled;
        RefreshTitle();
    }

    //------------------------------------------------------------------------------------------------
    protected void RefreshTitle()
    {
        if (!m_wTitle)
            return;

        if (m_bInfiniteAmmo && m_bDance)
        {
            m_wTitle.SetText("GPS TATICO  //  MUN INF + DANCA");
            return;
        }

        if (m_bInfiniteAmmo)
        {
            m_wTitle.SetText("GPS TATICO  //  MUN INFINITA");
            return;
        }

        if (m_bDance)
        {
            m_wTitle.SetText("GPS TATICO  //  DANCA AI");
            return;
        }

        m_wTitle.SetText("GPS TATICO  //  FIX 3D");
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        if (m_wRoot)
        {
            m_wRoot.RemoveFromHierarchy();
            m_wRoot = null;
        }

        m_wTitle = null;
        m_wCoords = null;
        m_wGrid = null;
        m_wTelemetry = null;
        m_wStatus = null;

        m_sLastCoords = "";
        m_sLastGrid = "";
        m_sLastTelemetry = "";
        m_sLastStatus = "";
        m_bInfiniteAmmo = false;
        m_bDance = false;
    }
}
