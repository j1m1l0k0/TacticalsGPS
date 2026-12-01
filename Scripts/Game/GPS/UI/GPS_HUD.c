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
    // Linhas dos outros jogadores (ciano) e linha de inimigos (vermelho),
    // dentro do mesmo painel — ver GPS_Config.HUD_PLAYER_LINES.
    protected ref array<ref TextWidget> m_wPlayerLines;
    protected TextWidget m_wEnemy;

    protected string m_sLastCoords;
    protected string m_sLastGrid;
    protected string m_sLastTelemetry;
    protected string m_sLastStatus;
    protected string m_sLastEnemy;

    protected bool m_bInfiniteAmmo;
    protected bool m_bDance;
    protected bool m_bVehicleProtect;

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
        // esquerdo quando ligado pelo Numpad8. O painel cresceu para caber as
        // linhas de jogadores (Numpad4) e a linha de inimigos abaixo do status.
        const int panelW = 340;
        const int panelH = 122 + GPS_Config.HUD_PLAYER_LINES * 15 + 22;
        FrameSlot.SetAnchorMin(m_wRoot, 1, 1);
        FrameSlot.SetAnchorMax(m_wRoot, 1, 1);
        FrameSlot.SetPos(m_wRoot, -panelW - 12, -panelH - 12);
        FrameSlot.SetSize(m_wRoot, panelW, panelH);

        m_wTitle = CreateText(ws, m_wRoot, "GPS_Title", 10, 6, 320, 18, 13, new Color(0.49, 1.0, 0.70, 1.0));
        if (m_wTitle)
            m_wTitle.SetText("GPS TATICO  //  FIX 3D");

        m_wCoords = CreateText(ws, m_wRoot, "GPS_Coords", 10, 28, 320, 22, 16, new Color(0.90, 1.0, 0.90, 1.0));
        m_wGrid = CreateText(ws, m_wRoot, "GPS_Grid", 10, 54, 320, 18, 12, new Color(0.70, 0.90, 0.78, 1.0));
        m_wTelemetry = CreateText(ws, m_wRoot, "GPS_Telemetry", 10, 76, 320, 18, 12, new Color(0.70, 0.90, 0.78, 1.0));
        m_wStatus = CreateText(ws, m_wRoot, "GPS_Status", 10, 100, 320, 18, 11, new Color(0.55, 0.80, 0.62, 1.0));
        if (m_wStatus)
            m_wStatus.SetText("AGUARDANDO POSICAO...");

        // Linhas dos outros jogadores: "Nome  123 m  045 N" (ciano).
        m_wPlayerLines = new array<ref TextWidget>();
        int py = 122;
        for (int i = 0; i < GPS_Config.HUD_PLAYER_LINES; i++)
        {
            TextWidget t = CreateText(ws, m_wRoot, "GPS_Player" + i, 10, py, 320, 15, 10, new Color(0.55, 0.90, 1.0, 1.0));
            m_wPlayerLines.Insert(t);
            py += 15;
        }

        // Linha de inimigos: "INIMIGOS 3  PROX 87 m  045 N" (vermelho).
        m_wEnemy = CreateText(ws, m_wRoot, "GPS_Enemy", 10, py + 2, 320, 16, 11, new Color(1.0, 0.35, 0.30, 1.0));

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
    // Atualiza as linhas de outros jogadores (Numpad4) e a linha de inimigos.
    // lines vazio (ou null) limpa as linhas de jogadores; enemy vazio esconde a
    // linha de inimigos (nenhum NPC hostil por perto).
    void UpdatePlayers(array<string> lines, string enemy)
    {
        if (!m_wRoot)
            return;

        if (m_wPlayerLines)
        {
            for (int i = 0; i < m_wPlayerLines.Count(); i++)
            {
                string txt = "";
                if (lines && i < lines.Count())
                    txt = lines[i];

                TextWidget t = m_wPlayerLines[i];
                if (t && t.GetText() != txt)
                    t.SetText(txt);
            }
        }

        if (m_wEnemy && enemy != m_sLastEnemy)
        {
            m_wEnemy.SetText(enemy);
            m_sLastEnemy = enemy;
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
    // Indicador de combustível/antidano infinitos dos veículos (Numpad5).
    void SetVehicleProtect(bool enabled)
    {
        m_bVehicleProtect = enabled;
        RefreshTitle();
    }

    //------------------------------------------------------------------------------------------------
    // Monta o título com os modos ativos. Um modo sozinho mantém o nome longo
    // original ("MUN INFINITA", "DANCA AI", "VEIC INF"); combinados, usa as
    // siglas separadas por " + ".
    protected void RefreshTitle()
    {
        if (!m_wTitle)
            return;

        int modes = 0;
        if (m_bInfiniteAmmo)
            modes++;
        if (m_bDance)
            modes++;
        if (m_bVehicleProtect)
            modes++;

        if (modes == 0)
        {
            m_wTitle.SetText("GPS TATICO  //  FIX 3D");
            return;
        }

        if (modes == 1)
        {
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

            m_wTitle.SetText("GPS TATICO  //  VEIC INF");
            return;
        }

        // Combinados, usa siglas curtas para caber nos 320 px do título.
        string suffix = "";
        if (m_bInfiniteAmmo)
            suffix = "MUN";
        if (m_bDance)
            suffix = AppendMode(suffix, "DANCA");
        if (m_bVehicleProtect)
            suffix = AppendMode(suffix, "VEIC");

        m_wTitle.SetText("GPS TATICO  //  " + suffix);
    }

    //------------------------------------------------------------------------------------------------
    protected string AppendMode(string suffix, string mode)
    {
        if (suffix == "")
            return mode;
        return suffix + " + " + mode;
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
        m_wPlayerLines = null;
        m_wEnemy = null;

        m_sLastCoords = "";
        m_sLastGrid = "";
        m_sLastTelemetry = "";
        m_sLastStatus = "";
        m_sLastEnemy = "";
        m_bInfiniteAmmo = false;
        m_bDance = false;
        m_bVehicleProtect = false;
    }
}
