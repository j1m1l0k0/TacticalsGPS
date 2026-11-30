//------------------------------------------------------------------------------------------------
// GPS_MapMarker.c
// Representação do jogador no mapa.
//
// O MapItem mantém apenas o texto de informação (hover). O desenho visível é
// um PONTO LARANJA com um SOLDADO escuro por cima, desenhado num CanvasWidget
// filho do menu do mapa. Não depende de imageset, texture nem GUID.
//
// Padrão copiado do vanilla SCR_MapDescriptorManualCameraComponent:
//   GetMapMenuRoot() -> CanvasWidget -> SetDrawCommands()
//   SCR_MapEntity.WorldToScreenCustom(...) -> coordenadas do canvas
//------------------------------------------------------------------------------------------------

class GPS_MapMarker
{
    protected MapItem m_Item;
    protected bool m_bActive;
    protected string m_sLastInfo;

    protected SCR_MapEntity m_MapEntity;
    protected CanvasWidget m_Canvas;

    protected ref PolygonDrawCommand m_DotOutline;
    protected ref PolygonDrawCommand m_DotFill;
    protected ref array<ref CanvasWidgetCommand> m_Commands;
    protected ref array<ref array<float> > m_Strokes;
    protected ref array<ref LineDrawCommand> m_Lines;

    protected bool m_bShowOthers;
    protected ref array<ref PolygonDrawCommand> m_OtherDots;
    protected ref array<ref TextDrawCommand> m_OtherLabels;
    protected ref array<ref PolygonDrawCommand> m_EnemyDots;
    protected ref array<ref PolygonDrawCommand> m_BotDots;
    protected ref array<ref PolygonDrawCommand> m_HeliDots;
    protected ref array<ref PolygonDrawCommand> m_TankDots;

    //------------------------------------------------------------------------------------------------
    bool IsActive()
    {
        return m_bActive;
    }

    //------------------------------------------------------------------------------------------------
    bool OnMapOpen()
    {
        if (m_bActive && m_Item)
            return true;

        m_MapEntity = SCR_MapEntity.GetMapInstance();
        if (!m_MapEntity)
            return false;

        m_Item = m_MapEntity.CreateCustomMapItem();
        if (!m_Item)
            return false;

        m_Item.SetBaseType(EMapDescriptorType.MDT_CURPOS);
        if (GPS_Config.MARKER_IMAGE_DEF != "")
            m_Item.SetImageDef(GPS_Config.MARKER_IMAGE_DEF);

        m_Item.SetVisible(true);
        m_Item.SetPriority(1000);
        m_Item.SetDisplayName("JOGADOR");
        m_Item.SetInfoText("Posicao GPS do jogador");

        MapDescriptorProps props = m_Item.GetProps();
        if (props)
        {
            // O desenho passa a ser o canvas, então escondemos o ícone padrão.
            props.SetIconVisible(false);
            props.SetTextVisible(false);
            props.Activate(true);
            m_Item.SetProps(props);
        }

        CreateCanvas();

        m_sLastInfo = "";
        m_bActive = true;
        return true;
    }

    //------------------------------------------------------------------------------------------------
    protected void CreateCanvas()
    {
        Widget root = m_MapEntity.GetMapMenuRoot();
        if (!root)
            return;

        WorkspaceWidget ws = GetGame().GetWorkspace();
        if (!ws)
            return;

        Widget w = ws.CreateWidget(WidgetType.CanvasWidgetTypeID, WidgetFlags.VISIBLE, new Color(0, 0, 0, 0), 999, root);
        m_Canvas = CanvasWidget.Cast(w);
        if (!m_Canvas)
            return;

        m_Canvas.SetName("GPS_MapMarker_Canvas");
        FrameSlot.SetAnchorMin(m_Canvas, 0, 0);
        FrameSlot.SetAnchorMax(m_Canvas, 1, 1);
        m_Canvas.SetZOrder(999);

        m_Commands = new array<ref CanvasWidgetCommand>();

        // Inimigos por baixo, depois bots, helicopteros, tanques e outros jogadores;
        // o nosso ponto vai por cima.
        BuildEnemyCommands();
        BuildBotCommands();
        BuildHeliCommands();
        BuildTankCommands();
        BuildOtherCommands();

        Color outlineColor = new Color(0.05, 0.03, 0.02, 1.0);
        Color dotColor = new Color(GPS_Config.MARKER_DOT_R, GPS_Config.MARKER_DOT_G, GPS_Config.MARKER_DOT_B, 1.0);

        m_DotOutline = new PolygonDrawCommand();
        m_DotOutline.m_iColor = outlineColor.PackToInt();

        m_DotFill = new PolygonDrawCommand();
        m_DotFill.m_iColor = dotColor.PackToInt();

        m_Commands.Insert(m_DotOutline);
        m_Commands.Insert(m_DotFill);

        BuildStrokes();

        foreach (ref LineDrawCommand cmd : m_Lines)
            m_Commands.Insert(cmd);

        m_Canvas.SetDrawCommands(m_Commands);
    }

    //------------------------------------------------------------------------------------------------
    // Pool de pontos/labels para os outros jogadores (ciano, menor que o nosso).
    protected void BuildOtherCommands()
    {
        m_OtherDots = new array<ref PolygonDrawCommand>();
        m_OtherLabels = new array<ref TextDrawCommand>();

        Color otherColor = new Color(0.25, 0.85, 1.0, 1.0);
        Color labelColor = new Color(0.90, 0.98, 1.0, 1.0);

        for (int i = 0; i < GPS_Config.MAX_OTHER_PLAYERS; i++)
        {
            PolygonDrawCommand dot = new PolygonDrawCommand();
            dot.m_iColor = otherColor.PackToInt();
            dot.m_Vertices = new array<float>();
            m_OtherDots.Insert(dot);
            m_Commands.Insert(dot);

            TextDrawCommand label = new TextDrawCommand();
            label.m_iColor = labelColor.PackToInt();
            label.m_fSize = 11.0;
            label.m_Position = { 0, 0, 0 };
            label.m_sText = "";
            m_OtherLabels.Insert(label);
            m_Commands.Insert(label);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Pool de pontos vermelhos para NPCs inimigos (sem texto, para nao poluir o mapa).
    protected void BuildEnemyCommands()
    {
        m_EnemyDots = new array<ref PolygonDrawCommand>();

        Color enemyColor = new Color(1.0, 0.12, 0.08, 1.0);
        for (int i = 0; i < GPS_Config.MAX_ENEMIES; i++)
        {
            PolygonDrawCommand dot = new PolygonDrawCommand();
            dot.m_iColor = enemyColor.PackToInt();
            dot.m_Vertices = new array<float>();
            m_EnemyDots.Insert(dot);
            m_Commands.Insert(dot);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawEnemies(GPS_EnemyRadar radar)
    {
        if (!m_EnemyDots || !m_MapEntity || !radar)
            return;

        int count = radar.Count();
        float radius = GPS_Config.ENEMY_DOT_RADIUS_MAP;

        for (int i = 0; i < m_EnemyDots.Count(); i++)
        {
            if (i >= count)
            {
                m_EnemyDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = radar.Get(i);
            int sx, sy;
            m_MapEntity.WorldToScreenCustom(p[0], p[2], sx, sy, m_MapEntity.GetCurrentZoom(), true);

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
    // Pool de pontos verdes para a equipe de bots aliados.
    protected void BuildBotCommands()
    {
        m_BotDots = new array<ref PolygonDrawCommand>();

        Color botColor = new Color(0.20, 1.0, 0.35, 1.0);
        for (int i = 0; i < GPS_Config.BOT_COUNT; i++)
        {
            PolygonDrawCommand dot = new PolygonDrawCommand();
            dot.m_iColor = botColor.PackToInt();
            dot.m_Vertices = new array<float>();
            m_BotDots.Insert(dot);
            m_Commands.Insert(dot);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawBots(GPS_Bots bots)
    {
        if (!m_BotDots || !m_MapEntity || !bots)
            return;

        int count = bots.Count();
        float radius = GPS_Config.BOT_DOT_RADIUS_MAP;

        for (int i = 0; i < m_BotDots.Count(); i++)
        {
            if (i >= count)
            {
                m_BotDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = bots.Get(i);
            int sx, sy;
            m_MapEntity.WorldToScreenCustom(p[0], p[2], sx, sy, m_MapEntity.GetCurrentZoom(), true);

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
    // Pool de pontos amarelos para helicopteros.
    protected void BuildHeliCommands()
    {
        m_HeliDots = new array<ref PolygonDrawCommand>();

        Color heliColor = new Color(1.0, 0.85, 0.10, 1.0);
        for (int i = 0; i < GPS_Config.HELI_COUNT; i++)
        {
            PolygonDrawCommand dot = new PolygonDrawCommand();
            dot.m_iColor = heliColor.PackToInt();
            dot.m_Vertices = new array<float>();
            m_HeliDots.Insert(dot);
            m_Commands.Insert(dot);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawHelis(GPS_Helicopters helis)
    {
        if (!m_HeliDots || !m_MapEntity || !helis)
            return;

        int count = helis.Count();
        float radius = GPS_Config.HELI_DOT_RADIUS_MAP;

        for (int i = 0; i < m_HeliDots.Count(); i++)
        {
            if (i >= count)
            {
                m_HeliDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = helis.Get(i);
            int sx, sy;
            m_MapEntity.WorldToScreenCustom(p[0], p[2], sx, sy, m_MapEntity.GetCurrentZoom(), true);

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
    // Pool de pontos laranja para tanques.
    protected void BuildTankCommands()
    {
        m_TankDots = new array<ref PolygonDrawCommand>();

        Color tankColor = new Color(1.0, 0.45, 0.05, 1.0);
        for (int i = 0; i < GPS_Config.TANK_COUNT; i++)
        {
            PolygonDrawCommand dot = new PolygonDrawCommand();
            dot.m_iColor = tankColor.PackToInt();
            dot.m_Vertices = new array<float>();
            m_TankDots.Insert(dot);
            m_Commands.Insert(dot);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawTanks(GPS_Tanks tanks)
    {
        if (!m_TankDots || !m_MapEntity || !tanks)
            return;

        int count = tanks.Count();
        float radius = GPS_Config.TANK_DOT_RADIUS_MAP;

        for (int i = 0; i < m_TankDots.Count(); i++)
        {
            if (i >= count)
            {
                m_TankDots[i].m_Vertices = new array<float>();
                continue;
            }

            vector p = tanks.Get(i);
            int sx, sy;
            m_MapEntity.WorldToScreenCustom(p[0], p[2], sx, sy, m_MapEntity.GetCurrentZoom(), true);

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
    void SetShowOthers(bool show)
    {
        if (m_bShowOthers == show)
            return;

        m_bShowOthers = show;
        if (!show)
            ClearOthers();
    }

    protected void ClearOthers()
    {
        if (!m_OtherDots)
            return;

        foreach (ref PolygonDrawCommand dot : m_OtherDots)
            dot.m_Vertices = new array<float>();
        foreach (ref TextDrawCommand label : m_OtherLabels)
            label.m_sText = "";

        if (m_Canvas)
            m_Canvas.SetDrawCommands(m_Commands);
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawOthers(int localId)
    {
        if (!m_OtherDots || !m_OtherLabels || !m_MapEntity)
            return;

        int idx = 0;
        array<int> ids = new array<int>();
        PlayerManager pm = GetGame().GetPlayerManager();
        if (!pm)
            return;

        pm.GetPlayers(ids);
        foreach (int pid : ids)
        {
            if (idx >= m_OtherDots.Count())
                break;
            if (pid == localId)
                continue;

            IEntity ent = pm.GetPlayerControlledEntity(pid);
            if (!ent)
                continue;

            vector p = ent.GetOrigin();
            int sx, sy;
            m_MapEntity.WorldToScreenCustom(p[0], p[2], sx, sy, m_MapEntity.GetCurrentZoom(), true);

            array<float> verts = new array<float>();
            for (int i = 0; i < 12; i++)
            {
                float a = (i * 30) * Math.DEG2RAD;
                verts.Insert(sx + 5.0 * Math.Cos(a));
                verts.Insert(sy + 5.0 * Math.Sin(a));
            }
            m_OtherDots[idx].m_Vertices = verts;
            m_OtherLabels[idx].m_Position = { sx + 7, sy - 6, 0 };
            m_OtherLabels[idx].m_sText = pm.GetPlayerName(pid);
            idx++;
        }

        for (int k = idx; k < m_OtherDots.Count(); k++)
        {
            m_OtherDots[k].m_Vertices = new array<float>();
            m_OtherLabels[k].m_sText = "";
        }
    }

    //------------------------------------------------------------------------------------------------
    // Traços do soldado em coordenadas locais (centro = 0,0; Y cresce para baixo).
    protected void AddStroke(array<float> pts)
    {
        m_Strokes.Insert(pts);
    }

    protected void AddSegment(float x1, float y1, float x2, float y2)
    {
        array<float> pts = new array<float>();
        pts.Insert(x1);
        pts.Insert(y1);
        pts.Insert(x2);
        pts.Insert(y2);
        AddStroke(pts);
    }

    protected void BuildStrokes()
    {
        m_Strokes = new array<ref array<float> >();
        m_Lines = new array<ref LineDrawCommand>();

        // Capacete: arco de 180 a 360 graus com centro em (0,-3), raio 8.
        array<float> dome = new array<float>();
        for (int i = 0; i <= 12; i++)
        {
            float a = (180 + i * 15) * Math.DEG2RAD;
            dome.Insert(8.0 * Math.Cos(a));
            dome.Insert(-3.0 + 8.0 * Math.Sin(a));
        }
        AddStroke(dome);

        // Aba do capacete.
        AddSegment(-9, -3, 9, -3);

        // Dois "V" (grau de patente).
        array<float> chev1 = new array<float>();
        chev1.Insert(-3); chev1.Insert(-7);
        chev1.Insert(0);  chev1.Insert(-9);
        chev1.Insert(3);  chev1.Insert(-7);
        AddStroke(chev1);

        array<float> chev2 = new array<float>();
        chev2.Insert(-3); chev2.Insert(-5);
        chev2.Insert(0);  chev2.Insert(-7);
        chev2.Insert(3);  chev2.Insert(-5);
        AddStroke(chev2);

        // Rosto: arco inferior de 0 a 180 graus, centro (0,-2).
        array<float> face = new array<float>();
        for (int j = 0; j <= 12; j++)
        {
            float b = (j * 15) * Math.DEG2RAD;
            face.Insert(6.0 * Math.Cos(b));
            face.Insert(-2.0 + 8.0 * Math.Sin(b));
        }
        AddStroke(face);

        // Ombros e pescoço.
        array<float> shoulderL = new array<float>();
        shoulderL.Insert(-12); shoulderL.Insert(14);
        shoulderL.Insert(-10); shoulderL.Insert(9);
        shoulderL.Insert(-7);  shoulderL.Insert(6);
        shoulderL.Insert(-4);  shoulderL.Insert(5);
        AddStroke(shoulderL);

        array<float> shoulderR = new array<float>();
        shoulderR.Insert(12); shoulderR.Insert(14);
        shoulderR.Insert(10); shoulderR.Insert(9);
        shoulderR.Insert(7);  shoulderR.Insert(6);
        shoulderR.Insert(4);  shoulderR.Insert(5);
        AddStroke(shoulderR);

        array<float> collar = new array<float>();
        collar.Insert(-4); collar.Insert(5);
        collar.Insert(0);  collar.Insert(10);
        collar.Insert(4);  collar.Insert(5);
        AddStroke(collar);

        // Bolsos do uniforme.
        array<float> pocketL = new array<float>();
        pocketL.Insert(-7); pocketL.Insert(11);
        pocketL.Insert(-7); pocketL.Insert(15);
        pocketL.Insert(-4); pocketL.Insert(15);
        pocketL.Insert(-4); pocketL.Insert(11);
        AddStroke(pocketL);

        array<float> pocketR = new array<float>();
        pocketR.Insert(7); pocketR.Insert(11);
        pocketR.Insert(7); pocketR.Insert(15);
        pocketR.Insert(4); pocketR.Insert(15);
        pocketR.Insert(4); pocketR.Insert(11);
        AddStroke(pocketR);

        // Traço escuro por cima do laranja: contraste alto.
        Color lineColor = new Color(0.05, 0.03, 0.02, 1.0);
        foreach (ref array<float> stroke : m_Strokes)
        {
            LineDrawCommand cmd = new LineDrawCommand();
            cmd.m_iColor = lineColor.PackToInt();
            cmd.m_fWidth = GPS_Config.MARKER_LINE_WIDTH;
            m_Lines.Insert(cmd);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void DrawIcon(int sx, int sy, float heading)
    {
        if (!m_Canvas || !m_DotFill || !m_DotOutline)
            return;

        float radius = GPS_Config.MARKER_ICON_RADIUS;
        float outline = radius + GPS_Config.MARKER_OUTLINE_WIDTH;

        array<float> fillVerts = new array<float>();
        array<float> outlineVerts = new array<float>();
        for (int i = 0; i < 24; i++)
        {
            float a = (i * 15) * Math.DEG2RAD;
            float ca = Math.Cos(a);
            float sa = Math.Sin(a);
            fillVerts.Insert(sx + radius * ca);
            fillVerts.Insert(sy + radius * sa);
            outlineVerts.Insert(sx + outline * ca);
            outlineVerts.Insert(sy + outline * sa);
        }

        m_DotOutline.m_Vertices = outlineVerts;
        m_DotFill.m_Vertices = fillVerts;

        float ang = heading * Math.DEG2RAD;
        float ca2 = Math.Cos(ang);
        float sa2 = Math.Sin(ang);
        float scale = GPS_Config.MARKER_SOLDIER_SCALE;

        for (int k = 0; k < m_Lines.Count(); k++)
        {
            array<float> local = m_Strokes[k];
            array<float> screen = new array<float>();
            for (int n = 0; n < local.Count(); n += 2)
            {
                float lx = local[n] * scale;
                float ly = local[n + 1] * scale;
                screen.Insert(sx + lx * ca2 - ly * sa2);
                screen.Insert(sy + lx * sa2 + ly * ca2);
            }
            m_Lines[k].m_Vertices = screen;
        }

        m_Canvas.SetDrawCommands(m_Commands);
    }

    //------------------------------------------------------------------------------------------------
    // worldPos: posição do jogador (x, y, z). heading em graus.
    void Update(vector worldPos, float heading, string info, int localId, GPS_EnemyRadar radar, GPS_Bots bots, GPS_Helicopters helis, GPS_Tanks tanks)
    {
        if (!m_bActive || !m_Item)
            return;

        m_Item.SetPos(worldPos[0], worldPos[2]);
        m_Item.SetAngle(heading);

        if (info != m_sLastInfo)
        {
            m_Item.SetInfoText(info);
            m_sLastInfo = info;
        }

        if (m_bShowOthers)
            DrawOthers(localId);

        DrawEnemies(radar);
        DrawBots(bots);
        DrawHelis(helis);
        DrawTanks(tanks);

        if (m_Canvas && m_MapEntity)
        {
            int sx, sy;
            m_MapEntity.WorldToScreenCustom(worldPos[0], worldPos[2], sx, sy, m_MapEntity.GetCurrentZoom(), true);
            DrawIcon(sx, sy, heading);
        }
    }

    //------------------------------------------------------------------------------------------------
    void OnMapClose()
    {
        if (m_Item)
        {
            m_Item.Recycle();
            m_Item = null;
        }

        if (m_Canvas)
        {
            m_Canvas.RemoveFromHierarchy();
            m_Canvas = null;
        }

        m_Commands = null;
        m_Strokes = null;
        m_Lines = null;
        m_OtherDots = null;
        m_OtherLabels = null;
        m_EnemyDots = null;
        m_BotDots = null;
        m_MapEntity = null;

        m_sLastInfo = "";
        m_bActive = false;
    }
}
