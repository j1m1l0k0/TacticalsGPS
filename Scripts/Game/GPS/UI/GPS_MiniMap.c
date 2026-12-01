//------------------------------------------------------------------------------------------------
// GPS_MiniMap.c
// Minimapa estilo GTA no canto da tela.
//
// O fundo NAO e uma textura: e o MapWidget do proprio jogo, alimentado pelo
// MapEntity global (GetGame().GetMapManager()). Nos "emprestamos" essa entidade
// com um MapConfiguration no modo MINIMAP, sem modulos nem componentes de UI.
//
// IMPORTANTE: depois de aberto, NAO chamamos SCR_MapEntity.SetZoom(),
// ZoomChange(), SetPan() nem WorldToScreenCustom(). Esses metodos disparam
// eventos/globais nativos que derrubam o jogo quando o MapEntity singleton e
// usado desta forma (access violation em 0x20, reproduzido em 1.9.0.42).
// Zoom e pan sao aplicados diretamente no MapWidget, e a projecao dos pontos
// e feita com a mesma aritmetica vanilla (Y invertido).
//
// Quando o mapa fullscreen abre, o vanilla fecha o nosso mapa (e um singleton).
// O controlador detecta o OnMapClose e reabre o minimapa depois que o menu fecha.
//
// Sem .layout, sem GUID e sem textura externa.
//------------------------------------------------------------------------------------------------

class GPS_MiniMap
{
    protected Widget m_wRoot;
    protected MapWidget m_wMap;
    protected CanvasWidget m_wOverlay;
    protected TextWidget m_wNorth;

    protected SCR_MapEntity m_MapEntity;
    protected bool m_bOpen;
    protected bool m_bReady;
    protected bool m_bShown;
    protected bool m_bZoomSet;

    protected ref array<ref CanvasWidgetCommand> m_Commands;
    protected ref PolygonDrawCommand m_ArrowFill;
    protected ref PolygonDrawCommand m_ArrowOutline;
    protected ref array<ref LineDrawCommand> m_BorderLines;
    protected ref array<ref PolygonDrawCommand> m_EnemyDots;
    protected ref array<ref PolygonDrawCommand> m_BotDots;
    protected ref array<ref PolygonDrawCommand> m_HeliDots;
    protected ref array<ref PolygonDrawCommand> m_TankDots;
    protected vector m_vMapSize;
    protected vector m_vMapOffset;
    protected bool m_bBoundsReady;

    //------------------------------------------------------------------------------------------------
    bool IsOpen()
    {
        return m_bOpen;
    }

    //------------------------------------------------------------------------------------------------
    // Usado para distinguir o nosso evento OnMapOpenComplete do mapa fullscreen.
    bool IsOwner(Widget root)
    {
        return root != null && root == m_wRoot;
    }

    //------------------------------------------------------------------------------------------------
    // Chamado pelo controlador quando o nosso config termina de abrir.
    void NotifyOpenComplete()
    {
        if (!m_bOpen)
            return;

        m_bReady = true;
    }

    //------------------------------------------------------------------------------------------------
    // O vanilla fechou o mapa (mapa fullscreen assumiu o singleton).
    void MarkExternallyClosed()
    {
        m_bOpen = false;
        m_bReady = false;
        m_bZoomSet = false;
        m_bBoundsReady = false;
    }

    //------------------------------------------------------------------------------------------------
    bool Open()
    {
        if (m_bOpen)
            return true;

        m_MapEntity = SCR_MapEntity.GetMapInstance();
        if (!m_MapEntity)
            return false;

        BaseGameMode gm = BaseGameMode.Cast(GetGame().GetGameMode());
        if (!gm)
            return false;

        SCR_MapConfigComponent cfgComp = SCR_MapConfigComponent.Cast(gm.FindComponent(SCR_MapConfigComponent));
        if (!cfgComp)
            return false;

        ResourceName gadgetCfg = cfgComp.GetGadgetMapConfig();
        if (gadgetCfg == "")
            return false;

        if (!CreateWidgets())
            return false;

        // Usa as camadas/propriedades reais do mundo (mesmo config do mapa de gadget).
        MapConfiguration cfg = m_MapEntity.SetupMapConfig(EMapEntityMode.MINIMAP, gadgetCfg, m_wRoot);
        if (!cfg)
            return false;

        cfg.MapEntityMode = EMapEntityMode.MINIMAP;

        // Sem modulos e sem componentes de UI: nao queremos compasso, grade,
        // marcadores ou layouts de menu dentro do minimapa.
        //
        // LEGEND_SCALE NAO pode ser removido: e ele que inicializa a fonte
        // usada pela regua de escala do MapWidget. Sem essa fonte o engine cai
        // com access violation em 0x20 ao desenhar a escala ("%0.0f m").
        cfg.Modules = new array<ref SCR_MapModuleBase>();
        cfg.Components = new array<ref SCR_MapUIBaseComponent>();
        cfg.OtherComponents = EMapOtherComponents.LEGEND_SCALE;

        m_MapEntity.OpenMap(cfg);

        // OpenMap desliga a renderizacao do personagem para o mapa fullscreen.
        // No minimapa o jogador continua vendo o proprio corpo normalmente.
        PlayerController plc = GetGame().GetPlayerController();
        if (plc)
            plc.SetCharacterCameraRenderActive(true);

        m_bOpen = true;
        m_bReady = false;
        m_bZoomSet = false;
        m_bBoundsReady = false;
        return true;
    }

    //------------------------------------------------------------------------------------------------
    protected bool CreateWidgets()
    {
        if (m_wRoot)
            return true;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return false;

        int w = GPS_Config.MINIMAP_W;
        int h = GPS_Config.MINIMAP_H;
        int b = GPS_Config.MINIMAP_BORDER;
        int mapW = w - b * 2;
        int mapH = h - b * 2 - GPS_Config.MINIMAP_BARS_H - 6;

        // Moldura: canto inferior esquerdo (o HUD do GPS usa o canto inferior
        // direito, entao nao ha sobreposicao quando os dois estao ligados).
        m_wRoot = ws.CreateWidget(WidgetType.PanelWidgetTypeID, WidgetFlags.VISIBLE, new Color(0.04, 0.05, 0.04, 0.92), 0);
        if (!m_wRoot)
            return false;

        m_wRoot.SetName("GPS_MiniMap_Root");
        m_wRoot.SetZOrder(60);
        FrameSlot.SetAnchorMin(m_wRoot, 0, 1);
        FrameSlot.SetAnchorMax(m_wRoot, 0, 1);
        FrameSlot.SetPos(m_wRoot, 12, -h - 12);
        FrameSlot.SetSize(m_wRoot, w, h);

        // MapWidget: o nome e obrigatorio, o SCR_MapEntity procura "MapWidget".
        Widget mapWgt = ws.CreateWidget(GameWidgetType.MapWidgetTypeID, WidgetFlags.VISIBLE, new Color(0, 0, 0, 1), 0, m_wRoot);
        m_wMap = MapWidget.Cast(mapWgt);
        if (m_wMap)
        {
            m_wMap.SetName("MapWidget");
            FrameSlot.SetAnchorMin(m_wMap, 0, 0);
            FrameSlot.SetAnchorMax(m_wMap, 0, 0);
            FrameSlot.SetPos(m_wMap, b, b);
            FrameSlot.SetSize(m_wMap, mapW, mapH);
        }

        // Canvas por cima do mapa: seta, moldura e indicador de norte.
        Widget ov = ws.CreateWidget(WidgetType.CanvasWidgetTypeID, WidgetFlags.VISIBLE, new Color(0, 0, 0, 0), 0, m_wRoot);
        m_wOverlay = CanvasWidget.Cast(ov);
        if (m_wOverlay)
        {
            m_wOverlay.SetName("GPS_MiniMap_Overlay");
            FrameSlot.SetAnchorMin(m_wOverlay, 0, 0);
            FrameSlot.SetAnchorMax(m_wOverlay, 0, 0);
            FrameSlot.SetPos(m_wOverlay, b, b);
            FrameSlot.SetSize(m_wOverlay, mapW, mapH);
            m_wOverlay.SetZOrder(2);
            BuildOverlayCommands();
        }

        m_wNorth = CreateText(ws, m_wRoot, "GPS_MiniMap_North", w - 22, b + 2, 18, 16, 13, new Color(1.0, 0.95, 0.85, 1.0));
        if (m_wNorth)
            m_wNorth.SetText("N");

        // Barras inferiores (decorativas, como na referencia).
        int barY = b + mapH + 4;
        int barH = GPS_Config.MINIMAP_BARS_H;
        CreateBar(ws, b, barY, 96, barH, new Color(0.62, 0.95, 0.66, 1.0));
        CreateBar(ws, b + 98, barY, 78, barH, new Color(0.28, 0.72, 0.98, 1.0));
        CreateBar(ws, b + 178, barY, w - b - 181, barH, new Color(0.98, 0.82, 0.22, 1.0));

        m_bShown = true;
        return m_wMap != null;
    }

    //------------------------------------------------------------------------------------------------
    protected TextWidget CreateText(WorkspaceWidget ws, Widget parent, string name, float x, float y, float tw, float th, int fontSize, Color color)
    {
        TextWidget t = TextWidget.Cast(ws.CreateWidget(WidgetType.TextWidgetTypeID, WidgetFlags.VISIBLE, color, 0, parent));
        if (!t)
            return null;

        t.SetName(name);
        FrameSlot.SetAnchorMin(t, 0, 0);
        FrameSlot.SetAnchorMax(t, 0, 0);
        FrameSlot.SetPos(t, x, y);
        FrameSlot.SetSize(t, tw, th);
        t.SetExactFontSize(fontSize);
        t.SetBold(true);
        t.SetShadow(1, 0xFF000000, 0.9, 1, 1);
        return t;
    }

    //------------------------------------------------------------------------------------------------
    protected void CreateBar(WorkspaceWidget ws, float x, float y, float bw, float bh, Color color)
    {
        Widget bar = ws.CreateWidget(WidgetType.PanelWidgetTypeID, WidgetFlags.VISIBLE, color, 0, m_wRoot);
        if (!bar)
            return;

        bar.SetName("GPS_MiniMap_Bar");
        FrameSlot.SetAnchorMin(bar, 0, 0);
        FrameSlot.SetAnchorMax(bar, 0, 0);
        FrameSlot.SetPos(bar, x, y);
        FrameSlot.SetSize(bar, bw, bh);
    }

    //------------------------------------------------------------------------------------------------
    protected void BuildOverlayCommands()
    {
        m_Commands = new array<ref CanvasWidgetCommand>();

        Color borderColor = new Color(0.02, 0.03, 0.02, 1.0);
        m_BorderLines = new array<ref LineDrawCommand>();
        for (int i = 0; i < 4; i++)
        {
            LineDrawCommand line = new LineDrawCommand();
            line.m_iColor = borderColor.PackToInt();
            line.m_fWidth = 2.0;
            line.m_Vertices = new array<float>();
            m_BorderLines.Insert(line);
            m_Commands.Insert(line);
        }

        // Pontos vermelhos dos inimigos ficam abaixo da seta do jogador.
        m_EnemyDots = new array<ref PolygonDrawCommand>();
        Color enemyColor = new Color(1.0, 0.12, 0.08, 1.0);
        for (int e = 0; e < GPS_Config.MAX_ENEMIES; e++)
        {
            PolygonDrawCommand dot = new PolygonDrawCommand();
            dot.m_iColor = enemyColor.PackToInt();
            dot.m_Vertices = new array<float>();
            m_EnemyDots.Insert(dot);
            m_Commands.Insert(dot);
        }

        // Pontos verdes para a equipe de bots aliados.
        m_BotDots = new array<ref PolygonDrawCommand>();
        Color botColor = new Color(0.20, 1.0, 0.35, 1.0);
        for (int b = 0; b < GPS_Config.BOT_COUNT; b++)
        {
            PolygonDrawCommand dotB = new PolygonDrawCommand();
            dotB.m_iColor = botColor.PackToInt();
            dotB.m_Vertices = new array<float>();
            m_BotDots.Insert(dotB);
            m_Commands.Insert(dotB);
        }

        // Pontos amarelos para helicopteros spawnados.
        m_HeliDots = new array<ref PolygonDrawCommand>();
        Color heliColor = new Color(1.0, 0.85, 0.10, 1.0);
        for (int h = 0; h < GPS_Config.HELI_COUNT; h++)
        {
            PolygonDrawCommand dotH = new PolygonDrawCommand();
            dotH.m_iColor = heliColor.PackToInt();
            dotH.m_Vertices = new array<float>();
            m_HeliDots.Insert(dotH);
            m_Commands.Insert(dotH);
        }

        // Pontos laranja-escuro para tanques spawnados.
        m_TankDots = new array<ref PolygonDrawCommand>();
        Color tankColor = new Color(1.0, 0.45, 0.05, 1.0);
        for (int t = 0; t < GPS_Config.TANK_COUNT; t++)
        {
            PolygonDrawCommand dotT = new PolygonDrawCommand();
            dotT.m_iColor = tankColor.PackToInt();
            dotT.m_Vertices = new array<float>();
            m_TankDots.Insert(dotT);
            m_Commands.Insert(dotT);
        }

        m_ArrowOutline = new PolygonDrawCommand();
        m_ArrowOutline.m_iColor = borderColor.PackToInt();
        m_ArrowOutline.m_Vertices = new array<float>();
        m_Commands.Insert(m_ArrowOutline);

        Color arrowColor = new Color(0.96, 0.98, 1.0, 1.0);
        m_ArrowFill = new PolygonDrawCommand();
        m_ArrowFill.m_iColor = arrowColor.PackToInt();
        m_ArrowFill.m_Vertices = new array<float>();
        m_Commands.Insert(m_ArrowFill);

        m_wOverlay.SetDrawCommands(m_Commands);
    }

    //------------------------------------------------------------------------------------------------
    void SetVisible(bool visible)
    {
        m_bShown = visible;
        if (m_wRoot)
            m_wRoot.SetVisible(visible);
    }

    //------------------------------------------------------------------------------------------------
    // Chamado a cada GPS_Config.UPDATE_INTERVAL pelo controlador.
    void Update(vector pos, float heading, GPS_EnemyRadar radar, GPS_Bots bots, GPS_Helicopters helis, GPS_Tanks tanks)
    {
        if (!m_bOpen || !m_bReady || !m_MapEntity || !m_wMap)
            return;

        // Zoom aplicado direto no MapWidget. SetZoom/ZoomChange do MapEntity
        // disparam eventos nativos que crasham o jogo (ver cabecalho).
        // Size()/Offset() tambem sao lidos uma unica vez, quando o mapa
        // termina de abrir, para nao tocar o singleton a cada tick.
        if (!m_bZoomSet)
        {
            float ppu = m_wMap.PixelPerUnit();
            if (ppu > 0.0001)
                m_wMap.SetZoom(GPS_Config.MINIMAP_ZOOM_PPU / ppu);

            m_vMapSize = m_MapEntity.Size();
            m_vMapOffset = m_MapEntity.Offset();
            m_bBoundsReady = m_vMapSize[2] > 0;
            m_bZoomSet = true;
        }

        CenterOnPlayer(pos);
        DrawEnemies(radar, pos);
        DrawBots(bots, pos);
        DrawHelis(helis, pos);
        DrawTanks(tanks, pos);
        DrawArrow(heading);
    }

    //------------------------------------------------------------------------------------------------
    // Centraliza o frame do MapWidget no jogador usando SetOffsetPx.
    // Mesma formula do WorldToScreenCustom vanilla, com o eixo Y invertido.
    // GetScreenSize devolve pixels ja escalados por DPI; SetOffsetPx espera
    // pixels escalados (como no vanilla: PosChange(DPIScale(panX), ...)).
    protected void CenterOnPlayer(vector pos)
    {
        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return;

        float w, h;
        m_wMap.GetScreenSize(w, h);

        if (!m_bBoundsReady)
            return;

        vector sz = m_vMapSize;
        vector off = m_vMapOffset;
        float zoom = GPS_Config.MINIMAP_ZOOM_PPU;

        float sx = (pos[0] - off[0]) * zoom;
        float sy = (sz[2] - pos[2] + off[2]) * zoom;

        float panX = ws.DPIUnscale(w) * 0.5 - sx;
        float panY = ws.DPIUnscale(h) * 0.5 - sy;

        m_wMap.SetOffsetPx({ ws.DPIScale(panX), ws.DPIScale(panY), 0 });
    }

    //------------------------------------------------------------------------------------------------
    // Projeta os inimigos no minimapa em relacao ao jogador (que fica no centro).
    // So precisamos do DELTA: o offset e o tamanho do mundo se cancelam.
    protected void DrawEnemies(GPS_EnemyRadar radar, vector playerPos)
    {
        if (!m_wOverlay || !m_EnemyDots || !radar)
            return;

        float w, h;
        m_wOverlay.GetScreenSize(w, h);
        float cx = w * 0.5;
        float cy = h * 0.5;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return;

        float radius = GPS_Config.ENEMY_DOT_RADIUS;
        float zoom = GPS_Config.MINIMAP_ZOOM_PPU;
        int count = radar.Count();

        for (int i = 0; i < m_EnemyDots.Count(); i++)
        {
            if (i >= count)
            {
                m_EnemyDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = radar.Get(i);
            float dx = (p[0] - playerPos[0]) * zoom;
            float dy = -(p[2] - playerPos[2]) * zoom; // eixo Y invertido no mapa

            float sx = cx + ws.DPIScale(dx);
            float sy = cy + ws.DPIScale(dy);

            // Fora da moldura: nao desenha (evita pontos em cima das barras).
            if (sx < -radius || sy < -radius || sx > w + radius || sy > h + radius)
            {
                m_EnemyDots[i].m_Vertices = new array<float>();
                continue;
            }

            array<float> verts = new array<float>();
            for (int n = 0; n < 12; n++)
            {
                float a = (n * 30) * Math.DEG2RAD;
                verts.Insert(sx + radius * Math.Cos(a));
                verts.Insert(sy + radius * Math.Sin(a));
            }
            m_EnemyDots[i].m_Vertices = verts;
        }
    }

    //------------------------------------------------------------------------------------------------
    // Projeta os bots aliados no minimapa em relacao ao jogador (centro).
    protected void DrawBots(GPS_Bots bots, vector playerPos)
    {
        if (!m_wOverlay || !m_BotDots || !bots)
            return;

        float w, h;
        m_wOverlay.GetScreenSize(w, h);
        float cx = w * 0.5;
        float cy = h * 0.5;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return;

        float radius = GPS_Config.BOT_DOT_RADIUS;
        float zoom = GPS_Config.MINIMAP_ZOOM_PPU;
        int count = bots.Count();

        for (int i = 0; i < m_BotDots.Count(); i++)
        {
            if (i >= count)
            {
                m_BotDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = bots.Get(i);
            float dx = (p[0] - playerPos[0]) * zoom;
            float dy = -(p[2] - playerPos[2]) * zoom;

            float sx = cx + ws.DPIScale(dx);
            float sy = cy + ws.DPIScale(dy);

            if (sx < -radius || sy < -radius || sx > w + radius || sy > h + radius)
            {
                m_BotDots[i].m_Vertices = new array<float>();
                continue;
            }

            array<float> verts = new array<float>();
            for (int n = 0; n < 12; n++)
            {
                float a = (n * 30) * Math.DEG2RAD;
                verts.Insert(sx + radius * Math.Cos(a));
                verts.Insert(sy + radius * Math.Sin(a));
            }
            m_BotDots[i].m_Vertices = verts;
        }
    }

    //------------------------------------------------------------------------------------------------
    // Projeta os helicopteros no minimapa em relacao ao jogador (centro).
    protected void DrawHelis(GPS_Helicopters helis, vector playerPos)
    {
        if (!m_wOverlay || !m_HeliDots || !helis)
            return;

        float w, h;
        m_wOverlay.GetScreenSize(w, h);
        float cx = w * 0.5;
        float cy = h * 0.5;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return;

        float radius = GPS_Config.HELI_DOT_RADIUS;
        float zoom = GPS_Config.MINIMAP_ZOOM_PPU;
        int count = helis.Count();

        for (int i = 0; i < m_HeliDots.Count(); i++)
        {
            if (i >= count)
            {
                m_HeliDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = helis.Get(i);
            float dx = (p[0] - playerPos[0]) * zoom;
            float dy = -(p[2] - playerPos[2]) * zoom;

            float sx = cx + ws.DPIScale(dx);
            float sy = cy + ws.DPIScale(dy);

            if (sx < -radius || sy < -radius || sx > w + radius || sy > h + radius)
            {
                m_HeliDots[i].m_Vertices = new array<float>();
                continue;
            }

            array<float> verts = new array<float>();
            for (int n = 0; n < 12; n++)
            {
                float a = (n * 30) * Math.DEG2RAD;
                verts.Insert(sx + radius * Math.Cos(a));
                verts.Insert(sy + radius * Math.Sin(a));
            }
            m_HeliDots[i].m_Vertices = verts;
        }
    }

    //------------------------------------------------------------------------------------------------
    // Projeta os tanques no minimapa em relacao ao jogador (centro).
    protected void DrawTanks(GPS_Tanks tanks, vector playerPos)
    {
        if (!m_wOverlay || !m_TankDots || !tanks)
            return;

        float w, h;
        m_wOverlay.GetScreenSize(w, h);
        float cx = w * 0.5;
        float cy = h * 0.5;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return;

        float radius = GPS_Config.TANK_DOT_RADIUS;
        float zoom = GPS_Config.MINIMAP_ZOOM_PPU;
        int count = tanks.Count();

        for (int i = 0; i < m_TankDots.Count(); i++)
        {
            if (i >= count)
            {
                m_TankDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = tanks.Get(i);
            float dx = (p[0] - playerPos[0]) * zoom;
            float dy = -(p[2] - playerPos[2]) * zoom;

            float sx = cx + ws.DPIScale(dx);
            float sy = cy + ws.DPIScale(dy);

            if (sx < -radius || sy < -radius || sx > w + radius || sy > h + radius)
            {
                m_TankDots[i].m_Vertices = new array<float>();
                continue;
            }

            array<float> verts = new array<float>();
            for (int n = 0; n < 12; n++)
            {
                float a = (n * 30) * Math.DEG2RAD;
                verts.Insert(sx + radius * Math.Cos(a));
                verts.Insert(sy + radius * Math.Sin(a));
            }
            m_TankDots[i].m_Vertices = verts;
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawArrow(float heading)
    {
        if (!m_wOverlay || !m_ArrowFill || !m_ArrowOutline || !m_BorderLines)
            return;

        float w, h;
        m_wOverlay.GetScreenSize(w, h);
        float cx = w * 0.5;
        float cy = h * 0.5;

        float s = GPS_Config.MINIMAP_ARROW_SCALE;
        float ang = heading * Math.DEG2RAD;
        float ca = Math.Cos(ang);
        float sa = Math.Sin(ang);

        // Triangulo: ponta, canto esquerdo, canto direito, reentrancia tras.
        array<float> local = new array<float>();
        local.Insert(0);    local.Insert(-15 * s);
        local.Insert(-9 * s); local.Insert(11 * s);
        local.Insert(0);    local.Insert(5 * s);
        local.Insert(9 * s); local.Insert(11 * s);

        array<float> verts = new array<float>();
        array<float> outline = new array<float>();
        for (int i = 0; i < local.Count(); i += 2)
        {
            float lx = local[i];
            float ly = local[i + 1];
            float rx = lx * ca - ly * sa;
            float ry = lx * sa + ly * ca;
            verts.Insert(cx + rx);
            verts.Insert(cy + ry);
            outline.Insert(cx + rx * 1.28);
            outline.Insert(cy + ry * 1.28);
        }

        m_ArrowOutline.m_Vertices = outline;
        m_ArrowFill.m_Vertices = verts;

        array<float> top = new array<float>();
        top.Insert(0); top.Insert(0); top.Insert(w); top.Insert(0);
        m_BorderLines[0].m_Vertices = top;

        array<float> right = new array<float>();
        right.Insert(w); right.Insert(0); right.Insert(w); right.Insert(h);
        m_BorderLines[1].m_Vertices = right;

        array<float> bottom = new array<float>();
        bottom.Insert(w); bottom.Insert(h); bottom.Insert(0); bottom.Insert(h);
        m_BorderLines[2].m_Vertices = bottom;

        array<float> left = new array<float>();
        left.Insert(0); left.Insert(h); left.Insert(0); left.Insert(0);
        m_BorderLines[3].m_Vertices = left;

        m_wOverlay.SetDrawCommands(m_Commands);
    }

    //------------------------------------------------------------------------------------------------
    void Close()
    {
        if (m_MapEntity && m_bOpen)
        {
            MapConfiguration cfg = m_MapEntity.GetMapConfig();
            if (cfg && cfg.RootWidgetRef == m_wRoot)
                m_MapEntity.CloseMap();
        }

        m_bOpen = false;
        m_bReady = false;
        m_bZoomSet = false;
        m_bBoundsReady = false;
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        Close();

        if (m_wRoot)
        {
            m_wRoot.RemoveFromHierarchy();
            m_wRoot = null;
        }

        m_wMap = null;
        m_wOverlay = null;
        m_wNorth = null;
        m_MapEntity = null;
        m_Commands = null;
        m_ArrowFill = null;
        m_ArrowOutline = null;
        m_BorderLines = null;
        m_EnemyDots = null;
        m_BotDots = null;
        m_HeliDots = null;
        m_TankDots = null;
        m_bShown = false;
    }
}
