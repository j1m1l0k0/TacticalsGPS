//------------------------------------------------------------------------------------------------
// GPS_PlayerController.c
// Ponto de entrada do mod.
//
// Usamos "modded class SCR_PlayerController" para não exigir edição de
// prefabs nem criação de GameMode customizado: o addon funciona ao ser
// carregado em qualquer game mode padrão.
//
// Fluxo:
//   OnUpdate (motor) -> acumula tempo -> a cada GPS_Config.UPDATE_INTERVAL
//   lê a posição do jogador local, converte e atualiza HUD + marcador.
//------------------------------------------------------------------------------------------------

modded class SCR_PlayerController
{
    protected ref GPS_Georeference m_GPSGeo;
    protected ref GPS_HUD m_GPSHud;
    protected ref GPS_MapMarker m_GPSMarker;

    protected bool m_bGPSReady;
    protected bool m_bGeoFromMap;
    protected bool m_bHudVisible;
    protected float m_fGPSTimer;

    protected bool m_bShowOthers;
    protected float m_fToggleCooldown;

    protected vector m_vGPSLastPos;
    protected bool m_bGPSHasLastPos;

    //------------------------------------------------------------------------------------------------
    override void OnUpdate(float timeSlice)
    {
        super.OnUpdate(timeSlice);

        if (!GetGame().InPlayMode())
            return;

        // Somente o controlador local desenha HUD/mapa (mesma checagem do vanilla).
        if (this != GetGame().GetPlayerController())
            return;

        IEntity player = GetControlledEntity();
        if (!player)
        {
            SetHudVisible(false);
            return;
        }

        if (!m_bGPSReady)
        {
            // Cria no máximo 1x por segundo (proteção se o workspace ainda não existir).
            m_fGPSTimer += timeSlice;
            if (m_fGPSTimer < 1.0)
                return;

            m_fGPSTimer = 0;
            InitGPS();
            if (!m_bGPSReady)
                return;
        }

        HandleInput(timeSlice);

        // Esconde o HUD quando qualquer menu (incluindo o mapa) estiver aberto.
        SetHudVisible(!GetGame().GetMenuManager().IsAnyMenuOpen());

        // Throttle: não faz nada até completar o intervalo.
        m_fGPSTimer += timeSlice;
        if (m_fGPSTimer < GPS_Config.UPDATE_INTERVAL)
            return;

        float dt = m_fGPSTimer;
        m_fGPSTimer = 0;

        TickGPS(player, dt);
    }

    //------------------------------------------------------------------------------------------------
    // Tecla O (action GadgetWatch / MapToolWatch) liga/desliga os outros jogadores.
    // CTRL+O é EditorSessionLoad (somente Workbench), por isso não serve no jogo.
    protected void HandleInput(float dt)
    {
        if (m_fToggleCooldown > 0)
        {
            m_fToggleCooldown -= dt;
            return;
        }

        InputManager im = GetGame().GetInputManager();
        if (!im)
            return;

        bool pressed = im.GetActionTriggered("GadgetWatch");
        if (!pressed)
            pressed = im.GetActionTriggered("MapToolWatch");
        if (!pressed)
            return;

        m_bShowOthers = !m_bShowOthers;
        if (m_GPSMarker)
            m_GPSMarker.SetShowOthers(m_bShowOthers);

        m_fToggleCooldown = 0.35;
    }

    //------------------------------------------------------------------------------------------------
    protected void InitGPS()
    {
        if (m_GPSHud)
            m_GPSHud.Destroy();

        m_GPSMarker = new GPS_MapMarker();
        m_GPSHud = new GPS_HUD();

        if (!m_GPSHud.Create())
        {
            m_GPSHud = null;
            return;
        }

        m_bGPSHasLastPos = false;
        m_bGeoFromMap = false;
        m_bHudVisible = false;
        m_fGPSTimer = 0;
        m_bShowOthers = false;
        m_fToggleCooldown = 0;
        if (m_GPSMarker)
            m_GPSMarker.SetShowOthers(false);

        EnsureGeoreference();

        SCR_MapEntity.GetOnMapOpenComplete().Insert(OnGPSMapOpen);
        SCR_MapEntity.GetOnMapClose().Insert(OnGPSMapClose);

        m_bGPSReady = true;
    }

    //------------------------------------------------------------------------------------------------
    // O tamanho do terreno só existe depois que SCR_MapEntity é criado.
    // Enquanto ele não existe usamos o fallback; quando aparece, recriamos
    // a georreferência uma única vez com o tamanho real.
    protected void EnsureGeoreference()
    {
        if (m_GPSGeo && m_bGeoFromMap)
            return;

        SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
        if (!mapEntity)
        {
            if (!m_GPSGeo)
                m_GPSGeo = GPS_Georeference.CreateDefault();
            return;
        }

        // A entidade de mapa pode existir antes de o terreno estar pronto.
        // Nesse caso mantemos o fallback e tentamos de novo no próximo tick.
        if (mapEntity.GetMapSizeX() <= 0 || mapEntity.GetMapSizeY() <= 0)
        {
            if (!m_GPSGeo)
                m_GPSGeo = GPS_Georeference.CreateDefault();
            return;
        }

        m_GPSGeo = GPS_Georeference.CreateDefault();
        m_bGeoFromMap = true;
    }

    //------------------------------------------------------------------------------------------------
    protected void SetHudVisible(bool visible)
    {
        if (!m_GPSHud || m_bHudVisible == visible)
            return;

        m_GPSHud.SetVisible(visible);
        m_bHudVisible = visible;
    }

    //------------------------------------------------------------------------------------------------
    protected void TickGPS(IEntity player, float dt)
    {
        EnsureGeoreference();
        if (!m_GPSGeo)
            return;

        vector pos = player.GetOrigin();
        vector ypr = player.GetYawPitchRoll();
        float yaw = GPS_Format.NormalizeHeading(ypr[0] + GPS_Config.HEADING_OFFSET);
        PlayerManager pm = GetGame().GetPlayerManager();
        int localId = -1;
        if (pm)
            localId = pm.GetPlayerIdFromControlledEntity(player);

        float lat;
        float lon;
        m_GPSGeo.WorldToLatLon(pos, lat, lon);

        // Velocidade por delta de posição (evita depender da física).
        float speed = 0;
        if (m_bGPSHasLastPos && dt > 0.001)
        {
            float dx = pos[0] - m_vGPSLastPos[0];
            float dz = pos[2] - m_vGPSLastPos[2];
            speed = Math.Sqrt(dx * dx + dz * dz) / dt;
        }

        m_vGPSLastPos = pos;
        m_bGPSHasLastPos = true;

        string coords = GPS_Format.DecimalDegrees(lat, lon);
        string grid = "GRID " + GPS_Format.Grid(pos);
        string telemetry = string.Format("ALT %1 m   HDG %2   VEL %3 km/h", (int)Math.Floor(pos[1]), GPS_Format.Heading(yaw), (int)Math.Floor(speed * 3.6));
        string status = "LAT/LON  " + GPS_Format.LatLonDMS(lat, lon);

        if (m_GPSHud)
            m_GPSHud.Update(coords, grid, telemetry, status);

        if (m_GPSMarker && m_GPSMarker.IsActive())
            m_GPSMarker.Update(pos, yaw, GPS_Format.LatLonDMS(lat, lon), localId);
    }

    //------------------------------------------------------------------------------------------------
    protected void OnGPSMapOpen(MapConfiguration config)
    {
        if (!m_bGPSReady || !m_GPSMarker)
            return;

        m_GPSMarker.OnMapOpen();

        IEntity player = GetControlledEntity();
        if (!player)
            return;

        EnsureGeoreference();
        if (!m_GPSGeo)
            return;

        vector pos = player.GetOrigin();
        vector ypr = player.GetYawPitchRoll();
        float yaw = GPS_Format.NormalizeHeading(ypr[0] + GPS_Config.HEADING_OFFSET);
        PlayerManager pm = GetGame().GetPlayerManager();
        int localId = -1;
        if (pm)
            localId = pm.GetPlayerIdFromControlledEntity(player);

        float lat;
        float lon;
        m_GPSGeo.WorldToLatLon(pos, lat, lon);
        m_GPSMarker.Update(pos, yaw, GPS_Format.LatLonDMS(lat, lon), localId);
    }

    //------------------------------------------------------------------------------------------------
    protected void OnGPSMapClose(MapConfiguration config)
    {
        if (m_GPSMarker)
            m_GPSMarker.OnMapClose();
    }

    //------------------------------------------------------------------------------------------------
    override void OnDestroyed(notnull Instigator killer)
    {
        super.OnDestroyed(killer);

        if (this != GetGame().GetPlayerController())
            return;

        TeardownGPS();
    }

    //------------------------------------------------------------------------------------------------
    protected void TeardownGPS()
    {
        SCR_MapEntity.GetOnMapOpenComplete().Remove(OnGPSMapOpen);
        SCR_MapEntity.GetOnMapClose().Remove(OnGPSMapClose);

        if (m_GPSMarker)
        {
            m_GPSMarker.OnMapClose();
            m_GPSMarker = null;
        }

        if (m_GPSHud)
        {
            m_GPSHud.Destroy();
            m_GPSHud = null;
        }

        m_bGPSReady = false;
        m_bGeoFromMap = false;
        m_bHudVisible = false;
        m_fGPSTimer = 0;
        m_bGPSHasLastPos = false;
        m_bShowOthers = false;
        m_fToggleCooldown = 0;
    }
}
