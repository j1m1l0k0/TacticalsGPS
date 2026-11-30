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
    protected ref GPS_MiniMap m_GPSMiniMap;
    protected ref GPS_EnemyRadar m_GPSRadar;
    protected ref GPS_Bots m_GPSBots;
    protected ref GPS_Helicopters m_GPSHelicopters;
    protected ref GPS_Tanks m_GPSTanks;

    protected bool m_bGPSReady;
    protected bool m_bGeoFromMap;
    protected bool m_bHudVisible;
    protected float m_fGPSTimer;

    protected bool m_bShowOthers;
    protected float m_fToggleCooldown;
    protected float m_fMiniMapReopen;
    protected float m_fMiniMapDelay;
    protected float m_fGearCooldown;
    protected float m_fBotCooldown;
    protected float m_fHeliCooldown;
    protected float m_fTankCooldown;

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

        bool menuOpen = GetGame().GetMenuManager().IsAnyMenuOpen();

        // Esconde o HUD e o minimapa quando qualquer menu estiver aberto.
        SetHudVisible(!menuOpen);
        if (m_GPSMiniMap)
            m_GPSMiniMap.SetVisible(!menuOpen);

        // Espera o mapa do jogo inicializar antes de "emprestar" o singleton.
        if (m_fMiniMapDelay > 0)
            m_fMiniMapDelay -= timeSlice;

        TryOpenMiniMap();

        // O mapa fullscreen fecha o nosso mapa (e um singleton). Reabre depois.
        if (m_fMiniMapReopen > 0)
        {
            m_fMiniMapReopen -= timeSlice;
            if (m_fMiniMapReopen <= 0 && !menuOpen)
                TryOpenMiniMap();
        }

        // Throttle: não faz nada até completar o intervalo.
        m_fGPSTimer += timeSlice;
        if (m_fGPSTimer < GPS_Config.UPDATE_INTERVAL)
            return;

        float dt = m_fGPSTimer;
        m_fGPSTimer = 0;

        TickGPS(player, dt);
    }

    //------------------------------------------------------------------------------------------------
    // O MapEntity e um singleton: abrimos o minimapa com um config MINIMAP
    // sanitizado (sem modulos/componentes) e Ele e fechado quando o mapa
    // fullscreen abre. Tentamos de novo ate conseguir.
    protected void TryOpenMiniMap()
    {
        if (!m_bGPSReady || !m_GPSMiniMap || m_GPSMiniMap.IsOpen())
            return;

        if (m_fMiniMapDelay > 0)
            return;

        // No modo campanha o MapEntity singleton tambem e usado pelo mapa
        // estrategico do jogo. Abrir o nosso minimapa durante a carga deixava
        // o singleton em estado invalido e derrubava o jogo (AV em 0x20).
        if (SCR_GameModeCampaign.Cast(GetGame().GetGameMode()))
            return;

        if (GetGame().GetMenuManager().IsAnyMenuOpen())
            return;

        m_GPSMiniMap.Open();
    }

    //------------------------------------------------------------------------------------------------
    // CTRL+B entrega a SVD com mira e munição cheia (leitura direta da tecla,
    // sem depender de action/config de input).
    protected void CheckGearKey()
    {
        int ctrl = Debug.KeyState(KeyCode.KC_LCONTROL);
        int shift = Debug.KeyState(KeyCode.KC_LSHIFT);
        int b = Debug.KeyState(KeyCode.KC_B);
        if (ctrl == 0 || b == 0 || shift != 0)
            return;

        Debug.ClearKey(KeyCode.KC_B);
        Debug.ClearKey(KeyCode.KC_LCONTROL);
        m_fGearCooldown = 1.0;

        IEntity player = GetControlledEntity();
        if (player)
            GPS_Gear.GiveSniper(player);
    }

    //------------------------------------------------------------------------------------------------
    // CTRL+SHIFT+O liga/desliga os outros jogadores no mapa.
    // A tecla O sozinha nao serve: ela ativa a bussola (GadgetWatch/MapToolWatch).
    // Leitura direta das teclas, sem depender de action/config de input.
    protected void CheckOthersKey()
    {
        int ctrl = Debug.KeyState(KeyCode.KC_LCONTROL);
        int shift = Debug.KeyState(KeyCode.KC_LSHIFT);
        int o = Debug.KeyState(KeyCode.KC_O);
        if (ctrl == 0 || shift == 0 || o == 0)
            return;

        Debug.ClearKey(KeyCode.KC_O);
        Debug.ClearKey(KeyCode.KC_LSHIFT);
        Debug.ClearKey(KeyCode.KC_LCONTROL);

        m_bShowOthers = !m_bShowOthers;
        if (m_GPSMarker)
            m_GPSMarker.SetShowOthers(m_bShowOthers);

        m_fToggleCooldown = 0.35;
    }

    //------------------------------------------------------------------------------------------------
    // CTRL+SHIFT+B spawna a equipe de bots aliados (uma vez por sessao).
    protected void CheckBotsKey()
    {
        int ctrl = Debug.KeyState(KeyCode.KC_LCONTROL);
        int shift = Debug.KeyState(KeyCode.KC_LSHIFT);
        int b = Debug.KeyState(KeyCode.KC_B);
        if (ctrl == 0 || shift == 0 || b == 0)
            return;

        Debug.ClearKey(KeyCode.KC_B);
        Debug.ClearKey(KeyCode.KC_LSHIFT);
        Debug.ClearKey(KeyCode.KC_LCONTROL);
        m_fBotCooldown = 1.0;

        IEntity player = GetControlledEntity();
        if (player && m_GPSBots)
            m_GPSBots.Spawn(player);
    }

    //------------------------------------------------------------------------------------------------
    // CTRL+SHIFT+H spawna helicopteros e os marca no mapa/minimapa.
    protected void CheckHeliKey()
    {
        int ctrl = Debug.KeyState(KeyCode.KC_LCONTROL);
        int shift = Debug.KeyState(KeyCode.KC_LSHIFT);
        int h = Debug.KeyState(KeyCode.KC_H);
        if (ctrl == 0 || shift == 0 || h == 0)
            return;

        Debug.ClearKey(KeyCode.KC_H);
        Debug.ClearKey(KeyCode.KC_LSHIFT);
        Debug.ClearKey(KeyCode.KC_LCONTROL);
        m_fHeliCooldown = 1.0;

        IEntity player = GetControlledEntity();
        if (player && m_GPSHelicopters)
            m_GPSHelicopters.Spawn(player);
    }

    //------------------------------------------------------------------------------------------------
    // CTRL+SHIFT+Y spawna os tanques configurados e os marca no mapa/minimapa.
    protected void CheckTankKey()
    {
        int ctrl = Debug.KeyState(KeyCode.KC_LCONTROL);
        int shift = Debug.KeyState(KeyCode.KC_LSHIFT);
        int y = Debug.KeyState(KeyCode.KC_Y);
        if (ctrl == 0 || shift == 0 || y == 0)
            return;

        Debug.ClearKey(KeyCode.KC_Y);
        Debug.ClearKey(KeyCode.KC_LSHIFT);
        Debug.ClearKey(KeyCode.KC_LCONTROL);
        m_fTankCooldown = 1.0;

        IEntity player = GetControlledEntity();
        if (player && m_GPSTanks)
            m_GPSTanks.Spawn(player);
    }

    //------------------------------------------------------------------------------------------------
    protected void HandleInput(float dt)
    {
        if (m_fGearCooldown > 0)
            m_fGearCooldown -= dt;
        else
            CheckGearKey();

        if (m_fBotCooldown > 0)
            m_fBotCooldown -= dt;
        else
            CheckBotsKey();

        if (m_fHeliCooldown > 0)
            m_fHeliCooldown -= dt;
        else
            CheckHeliKey();

        if (m_fTankCooldown > 0)
            m_fTankCooldown -= dt;
        else
            CheckTankKey();

        if (m_fToggleCooldown > 0)
            m_fToggleCooldown -= dt;
        else
            CheckOthersKey();
    }

    //------------------------------------------------------------------------------------------------
    protected void InitGPS()
    {
        if (m_GPSHud)
            m_GPSHud.Destroy();

        m_GPSMarker = new GPS_MapMarker();
        m_GPSHud = new GPS_HUD();
        m_GPSMiniMap = new GPS_MiniMap();
        m_GPSRadar = new GPS_EnemyRadar();
        m_GPSBots = new GPS_Bots();
        m_GPSHelicopters = new GPS_Helicopters();
        m_GPSTanks = new GPS_Tanks();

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
        m_fMiniMapReopen = 0;
        m_fMiniMapDelay = 3.0;
        m_fGearCooldown = 0;
        m_fBotCooldown = 0;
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

        // Varredura de NPCs hostis (a cada 0.5 s, posições relidas a 10 Hz).
        if (m_GPSRadar)
            m_GPSRadar.Update(dt, player);
        if (m_GPSBots)
            m_GPSBots.Update();
        if (m_GPSHelicopters)
            m_GPSHelicopters.Update();
        if (m_GPSTanks)
            m_GPSTanks.Update();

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
            m_GPSMarker.Update(pos, yaw, GPS_Format.LatLonDMS(lat, lon), localId, m_GPSRadar, m_GPSBots, m_GPSHelicopters, m_GPSTanks);

        if (m_GPSMiniMap)
            m_GPSMiniMap.Update(pos, yaw, m_GPSRadar, m_GPSBots, m_GPSHelicopters, m_GPSTanks);
    }

    //------------------------------------------------------------------------------------------------
    protected void OnGPSMapOpen(MapConfiguration config)
    {
        if (!m_bGPSReady)
            return;

        // O nosso minimapa tambem dispara o evento global; nao criamos o
        // marcador laranja dentro dele.
        if (m_GPSMiniMap && m_GPSMiniMap.IsOwner(config.RootWidgetRef))
        {
            m_GPSMiniMap.NotifyOpenComplete();
            return;
        }

        if (!m_GPSMarker)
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
        m_GPSMarker.Update(pos, yaw, GPS_Format.LatLonDMS(lat, lon), localId, m_GPSRadar, m_GPSBots, m_GPSHelicopters, m_GPSTanks);
    }

    //------------------------------------------------------------------------------------------------
    protected void OnGPSMapClose(MapConfiguration config)
    {
        if (m_GPSMarker)
            m_GPSMarker.OnMapClose();

        if (!m_bGPSReady || !m_GPSMiniMap || !config)
            return;

        if (m_GPSMiniMap.IsOwner(config.RootWidgetRef))
        {
            // Mapa fullscreen assumiu o singleton.
            m_GPSMiniMap.MarkExternallyClosed();
        }
        else
        {
            // Mapa fullscreen fechou: agenda a reabertura do minimapa.
            m_fMiniMapReopen = 0.8;
        }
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

        if (m_GPSMiniMap)
        {
            m_GPSMiniMap.Destroy();
            m_GPSMiniMap = null;
        }

        m_GPSRadar = null;
        m_GPSBots = null;
        m_GPSHelicopters = null;
        m_GPSTanks = null;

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
        m_fMiniMapReopen = 0;
        m_fMiniMapDelay = 3.0;
        m_fGearCooldown = 0;
        m_fBotCooldown = 0;
        m_fHeliCooldown = 0;
        m_fTankCooldown = 0;
    }
}
