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
    protected bool m_bMiniMapEnabled;
    protected bool m_bInfiniteAmmo;
    protected bool m_bVehicleProtect;
    protected bool m_bDanceActive;
    protected float m_fCommandCooldown;
    protected float m_fMiniMapReopen;
    protected float m_fMiniMapDelay;

    // Reforco periodico da ordem de embarque enquanto o jogador esta no veiculo.
    protected float m_fBotBoardRetry;

    // Veiculo em que o jogador estava no tick anterior (embarque automatico).
    protected IEntity m_GPSLastVehicle;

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

        if (m_fCommandCooldown > 0)
            m_fCommandCooldown -= timeSlice;

        bool menuOpen = GetGame().GetMenuManager().IsAnyMenuOpen();

        // Esconde o HUD e o minimapa quando qualquer menu estiver aberto.
        SetHudVisible(!menuOpen);
        if (m_GPSMiniMap)
        {
            // Se o minimapa foi desligado mas o mapa continua aberto no
            // singleton, fechamos de verdade: so esconder o widget deixava o
            // SCR_MapEntity preso com o mapa renderizando na tela.
            if (!m_bMiniMapEnabled && m_GPSMiniMap.IsOpen())
                m_GPSMiniMap.Close();

            m_GPSMiniMap.SetVisible(m_bMiniMapEnabled && !menuOpen);
        }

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
    //
    // O zoom e aplicado direto no MapWidget (SetZoom), nunca no SCR_MapEntity
    // (SetZoom/ZoomChange), que era a causa do AV em 0x20. Por isso o minimapa
    // tambem pode ser usado em campanha, ligado por Numpad8.
    protected void TryOpenMiniMap()
    {
        if (!m_bGPSReady || !m_GPSMiniMap || m_GPSMiniMap.IsOpen())
            return;

        if (!m_bMiniMapEnabled)
            return;

        // Espera o mapa do jogo inicializar antes de "emprestar" o singleton.
        if (m_fMiniMapDelay > 0)
            return;

        if (GetGame().GetMenuManager().IsAnyMenuOpen())
            return;

        // Nao emprestamos o singleton do mapa enquanto o mundo ainda esta
        // carregando. Com mods adicionais o carregamento demora mais e abrir
        // nessa janela derrubava o jogo com AV em 0x20.
        SCR_MapEntity mapEntity = SCR_MapEntity.GetMapInstance();
        if (!mapEntity || mapEntity.GetMapSizeX() <= 0 || mapEntity.GetMapSizeY() <= 0)
            return;

        m_GPSMiniMap.Open();
    }

    //------------------------------------------------------------------------------------------------
    // Atalhos pelo teclado numérico (NumLock ligado), sequência a partir de 0:
    //   "/" do numpad = M21 SWS + M61 AP, Numpad1 = bots, Numpad2 = helicópteros,
    //   Numpad3 = tanques, Numpad4 = outros jogadores,
    //   Numpad5 = combustível e antidano infinitos das viaturas,
    //   Numpad7 = munição infinita (jogador, helicópteros e tanques),
    //   Numpad8 = liga/desliga o minimapa (inclusive em campanha),
    //   Numpad9 = liga/desliga a dança dos soldados IA.
    // Debug.KeyState() nao e alimentado no executavel retail, entao as teclas
    // sao lidas como actions do InputManager (config de input do addon).
    protected void RegisterCommands()
    {
        InputManager im = GetGame().GetInputManager();
        if (!im)
            return;

        im.AddActionListener(GPS_Config.ACTION_GEAR, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_BOTS, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_HELICOPTERS, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_TANKS, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_OTHERS, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_INFINITE_AMMO, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_VEHICLE_PROTECT, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_MINIMAP, EActionTrigger.DOWN, OnGPSAction);
        im.AddActionListener(GPS_Config.ACTION_DANCE, EActionTrigger.DOWN, OnGPSAction);
    }

    //------------------------------------------------------------------------------------------------
    protected void UnregisterCommands()
    {
        InputManager im = GetGame().GetInputManager();
        if (!im)
            return;

        im.RemoveActionListener(GPS_Config.ACTION_GEAR, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_BOTS, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_HELICOPTERS, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_TANKS, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_OTHERS, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_INFINITE_AMMO, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_VEHICLE_PROTECT, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_MINIMAP, EActionTrigger.DOWN, OnGPSAction);
        im.RemoveActionListener(GPS_Config.ACTION_DANCE, EActionTrigger.DOWN, OnGPSAction);
    }

    //------------------------------------------------------------------------------------------------
    protected void OnGPSAction(float value = 0.0, EActionTrigger trigger = 0, string actionName = string.Empty)
    {
        if (!m_bGPSReady || m_fCommandCooldown > 0)
            return;
        if (this != GetGame().GetPlayerController())
            return;
        if (GetGame().GetMenuManager().IsAnyMenuOpen())
            return;

        IEntity player = GetControlledEntity();
        if (!player)
            return;

        m_fCommandCooldown = 0.3;

        if (actionName == GPS_Config.ACTION_GEAR)
            GPS_Gear.GiveM21(player);
        else if (actionName == GPS_Config.ACTION_BOTS)
        {
            if (m_GPSBots)
                m_GPSBots.Spawn(player);
        }
        else if (actionName == GPS_Config.ACTION_HELICOPTERS)
        {
            if (m_GPSHelicopters)
                m_GPSHelicopters.Spawn(player);
        }
        else if (actionName == GPS_Config.ACTION_TANKS)
        {
            if (m_GPSTanks)
                m_GPSTanks.Spawn(player);
        }
        else if (actionName == GPS_Config.ACTION_OTHERS)
        {
            m_bShowOthers = !m_bShowOthers;
            if (m_GPSMarker)
                m_GPSMarker.SetShowOthers(m_bShowOthers);
        }
        else if (actionName == GPS_Config.ACTION_INFINITE_AMMO)
        {
            RequestInfiniteAmmoToggle();
        }
        else if (actionName == GPS_Config.ACTION_VEHICLE_PROTECT)
        {
            RequestVehicleProtectToggle();
        }
        else if (actionName == GPS_Config.ACTION_MINIMAP)
        {
            m_bMiniMapEnabled = !m_bMiniMapEnabled;
            if (m_GPSMiniMap)
            {
                // Ao desligar, fecha o mapa no singleton (CloseMap), nao so
                // esconde o widget — senao o mapa gigante continuava na tela.
                if (!m_bMiniMapEnabled && m_GPSMiniMap.IsOpen())
                    m_GPSMiniMap.Close();

                m_GPSMiniMap.SetVisible(m_bMiniMapEnabled && !GetGame().GetMenuManager().IsAnyMenuOpen());
            }
        }
        else if (actionName == GPS_Config.ACTION_DANCE)
        {
            RequestDanceToggle();
        }
    }

    //------------------------------------------------------------------------------------------------
    // RPC: o cliente pede o spawn/ordens; o servidor e quem cria e simula a IA.
    // Sem isso, as entidades nascem apenas no cliente e ficam paradas.
    //------------------------------------------------------------------------------------------------
    void RequestBotsSpawn()
    {
        Rpc(RPC_GPS_SpawnBots);
    }

    //------------------------------------------------------------------------------------------------
    void RequestHelisSpawn()
    {
        Rpc(RPC_GPS_SpawnHelis);
    }

    //------------------------------------------------------------------------------------------------
    void RequestTanksSpawn()
    {
        Rpc(RPC_GPS_SpawnTanks);
    }

    //------------------------------------------------------------------------------------------------
    void RequestBotsBoard(RplId vehicleId)
    {
        if (!m_GPSBots)
            return;

        Rpc(RPC_GPS_BotsBoard, m_GPSBots.GetGroupId(), vehicleId);
    }

    //------------------------------------------------------------------------------------------------
    void RequestBotsFollow()
    {
        if (!m_GPSBots)
            return;

        Rpc(RPC_GPS_BotsFollow, m_GPSBots.GetGroupId());
    }

    //------------------------------------------------------------------------------------------------
    void RequestTankMove(RplId groupId, vector target)
    {
        Rpc(RPC_GPS_TankMove, groupId, target);
    }

    //------------------------------------------------------------------------------------------------
    void RequestHeliTakeoff(RplId groupId)
    {
        Rpc(RPC_GPS_HeliTakeoff, groupId);
    }

    //------------------------------------------------------------------------------------------------
    // Objetivo marcado no mapa: o piloto IA voa ate o ponto indicado.
    void RequestHeliObjective(RplId groupId, vector target)
    {
        Rpc(RPC_GPS_HeliObjective, groupId, target);
    }

    //------------------------------------------------------------------------------------------------
    void RequestVehicleTakeover(RplId groupId)
    {
        Rpc(RPC_GPS_VehicleTakeover, groupId);
    }

    //------------------------------------------------------------------------------------------------
    // Reembarque do motorista/piloto IA depois que o jogador devolve o veiculo.
    void RequestCrewReboard(RplId groupId, RplId vehicleId)
    {
        Rpc(RPC_GPS_CrewReboard, groupId, vehicleId);
    }

    //------------------------------------------------------------------------------------------------
    void RequestInfiniteAmmoToggle()
    {
        Rpc(RPC_GPS_ToggleInfiniteAmmo);
    }

    //------------------------------------------------------------------------------------------------
    void RequestVehicleProtectToggle()
    {
        Rpc(RPC_GPS_ToggleVehicleProtect);
    }

    //------------------------------------------------------------------------------------------------
    void RequestDanceToggle()
    {
        Rpc(RPC_GPS_ToggleDance);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_SpawnBots()
    {
        if (!Replication.IsServer())
            return;

        array<RplId> botIds = {};
        RplId groupId;
        GPS_Bots.ServerSpawn(GetPlayerId(), botIds, groupId);
        Rpc(RPC_GPS_BotsSpawned, botIds, groupId);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_SpawnTanks()
    {
        if (!Replication.IsServer())
            return;

        array<RplId> tankIds = {};
        array<RplId> groupIds = {};
        GPS_Tanks.ServerSpawn(GetPlayerId(), tankIds, groupIds);
        Rpc(RPC_GPS_TanksSpawned, tankIds, groupIds);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_SpawnHelis()
    {
        if (!Replication.IsServer())
            return;

        array<RplId> heliIds = {};
        array<RplId> groupIds = {};
        GPS_Helicopters.ServerSpawn(GetPlayerId(), heliIds, groupIds);
        Rpc(RPC_GPS_HelisSpawned, heliIds, groupIds);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_GPS_BotsSpawned(array<RplId> botIds, RplId groupId)
    {
        if (m_GPSBots)
            m_GPSBots.ApplySpawn(botIds, groupId);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_GPS_TanksSpawned(array<RplId> tankIds, array<RplId> groupIds)
    {
        if (m_GPSTanks)
            m_GPSTanks.ApplySpawn(tankIds, groupIds);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_GPS_HelisSpawned(array<RplId> heliIds, array<RplId> groupIds)
    {
        if (m_GPSHelicopters)
            m_GPSHelicopters.ApplySpawn(heliIds, groupIds);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_BotsBoard(RplId groupId, RplId vehicleId)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        IEntity vehicle = GPS_AICrew.ResolveEntity(vehicleId);
        if (!group || !vehicle)
            return;

        GPS_AICrew.OrderBoard(group, vehicle);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_BotsFollow(RplId groupId)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        if (!group)
            return;

        IEntity player = GetGame().GetPlayerManager().GetPlayerControlledEntity(GetPlayerId());
        if (!player)
            return;

        GPS_AICrew.AddFollowWaypoint(group, player);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_TankMove(RplId groupId, vector target)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        if (!group)
            return;

        GPS_AICrew.MoveGroupTo(group, target, GPS_Config.TANK_FOLLOW_DISTANCE);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_HeliTakeoff(RplId groupId)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        if (!group)
            return;

        GPS_AICrew.DriveTo(group, group.GetOrigin(), GPS_Config.HELI_WANDER_DISTANCE);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_HeliObjective(RplId groupId, vector target)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        if (!group)
            return;

        // Substitui o rumo aleatorio da decolagem pelo objetivo marcado.
        GPS_AICrew.MoveGroupTo(group, target, GPS_Config.HELI_OBJECTIVE_RADIUS);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_VehicleTakeover(RplId groupId)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        if (!group)
            return;

        PlayerManager pm = GetGame().GetPlayerManager();
        IEntity player = null;
        if (pm)
            player = pm.GetPlayerControlledEntity(GetPlayerId());

        GPS_AICrew.ReleaseVehicleControl(group, player);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_CrewReboard(RplId groupId, RplId vehicleId)
    {
        if (!Replication.IsServer())
            return;

        SCR_AIGroup group = SCR_AIGroup.Cast(GPS_AICrew.ResolveEntity(groupId));
        IEntity vehicle = GPS_AICrew.ResolveEntity(vehicleId);
        if (!group || !vehicle)
            return;

        GPS_AICrew.OrderDriverBoard(group, vehicle);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_ToggleInfiniteAmmo()
    {
        if (!Replication.IsServer())
            return;

        bool enabled = GPS_InfiniteAmmo.ToggleForPlayer(GetPlayerId());
        Rpc(RPC_GPS_InfiniteAmmoState, enabled);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_GPS_InfiniteAmmoState(bool enabled)
    {
        m_bInfiniteAmmo = enabled;
        if (m_GPSHud)
            m_GPSHud.SetInfiniteAmmo(enabled);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_ToggleVehicleProtect()
    {
        if (!Replication.IsServer())
            return;

        bool enabled = GPS_VehicleProtection.ToggleForPlayer(GetPlayerId());
        Rpc(RPC_GPS_VehicleProtectState, enabled);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_GPS_VehicleProtectState(bool enabled)
    {
        m_bVehicleProtect = enabled;
        if (m_GPSHud)
            m_GPSHud.SetVehicleProtect(enabled);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Server)]
    protected void RPC_GPS_ToggleDance()
    {
        if (!Replication.IsServer())
            return;

        bool enabled = GPS_Dance.ToggleForPlayer(GetPlayerId());
        Rpc(RPC_GPS_DanceState, enabled);
    }

    //------------------------------------------------------------------------------------------------
    [RplRpc(RplChannel.Reliable, RplRcver.Owner)]
    protected void RPC_GPS_DanceState(bool enabled)
    {
        m_bDanceActive = enabled;
        if (m_GPSHud)
            m_GPSHud.SetDance(enabled);
    }

    //------------------------------------------------------------------------------------------------
    // Detecta o embarque/desembarque do jogador e manda o grupo entrar no
    // mesmo veiculo (ou voltar a seguir a pe). Roda no cliente; a ordem e
    // executada no servidor via RPC.
    //
    // A ordem e repetida a cada GPS_Config.BOT_BOARD_RETRY segundos enquanto o
    // jogador continuar no veiculo e faltar alguem embarcar. Assim os soldados
    // que ficaram para tras (ou que perderam a ordem por outro comando) voltam
    // a correr para o veiculo, inclusive no helicoptero.
    protected void UpdateBotBoarding(IEntity player, float dt)
    {
        if (!m_GPSBots || !m_GPSBots.IsSpawned())
            return;

        ChimeraCharacter character = ChimeraCharacter.Cast(player);
        if (!character)
            return;

        IEntity vehicle = null;
        if (character.IsInVehicle())
        {
            CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
            if (access)
                vehicle = access.GetVehicleIn(character);
        }

        if (!vehicle)
        {
            // So pede para voltar a seguir quando o jogador realmente desembarca.
            if (m_GPSLastVehicle)
            {
                m_GPSLastVehicle = null;
                m_fBotBoardRetry = 0;
                if (m_GPSBots.GetGroupId().IsValid())
                    RequestBotsFollow();
            }
            return;
        }

        // Espera o RPC de spawn voltar com o grupo antes de mandar embarcar.
        if (!m_GPSBots.GetGroupId().IsValid())
            return;

        if (m_GPSBots.AllBotsInside(vehicle))
        {
            m_GPSLastVehicle = vehicle;
            m_fBotBoardRetry = 0;
            return;
        }

        // Veiculo novo: ordem imediata. Mesmo veiculo: reforca no intervalo.
        if (vehicle == m_GPSLastVehicle && m_fBotBoardRetry > 0)
        {
            m_fBotBoardRetry = m_fBotBoardRetry - dt;
            if (m_fBotBoardRetry > 0)
                return;
        }

        RplComponent vehicleRpl = RplComponent.Cast(vehicle.FindComponent(RplComponent));
        if (!vehicleRpl)
            return;

        m_GPSLastVehicle = vehicle;
        m_fBotBoardRetry = GPS_Config.BOT_BOARD_RETRY;
        RequestBotsBoard(vehicleRpl.Id());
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

        m_GPSBots.SetController(this);
        m_GPSHelicopters.SetController(this);
        m_GPSTanks.SetController(this);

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
        m_bInfiniteAmmo = false;
        m_bVehicleProtect = false;
        m_bDanceActive = false;
        m_fCommandCooldown = 0;
        m_fMiniMapReopen = 0;
        m_fMiniMapDelay = 8.0;
        // O minimapa comeca desligado em qualquer modo (Numpad8 liga).
        m_bMiniMapEnabled = GPS_Config.MINIMAP_DEFAULT_ON;
        m_GPSLastVehicle = null;
        m_fBotBoardRetry = 0;
        if (m_GPSMarker)
            m_GPSMarker.SetShowOthers(false);

        EnsureGeoreference();

        SCR_MapEntity.GetOnMapOpenComplete().Insert(OnGPSMapOpen);
        SCR_MapEntity.GetOnMapClose().Insert(OnGPSMapClose);

        RegisterCommands();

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
            m_GPSBots.Update(player);
        if (m_GPSHelicopters)
            m_GPSHelicopters.Update(player, dt, m_GPSBots);
        if (m_GPSTanks)
            m_GPSTanks.Update(player, dt);

        UpdateBotBoarding(player, dt);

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
        {
            m_GPSHud.Update(coords, grid, telemetry, status);

            // Dentro do proprio HUD: outros jogadores (Numpad4) e o inimigo
            // mais proximo (radar de NPCs hostis, sempre ativo).
            array<string> playerLines = new array<string>();
            if (m_bShowOthers)
                BuildPlayerLines(pos, yaw, localId, playerLines);

            m_GPSHud.UpdatePlayers(playerLines, BuildEnemyInfo(pos, yaw));
        }

        if (m_GPSMarker && m_GPSMarker.IsActive())
            m_GPSMarker.Update(pos, yaw, GPS_Format.LatLonDMS(lat, lon), localId, m_GPSRadar, m_GPSBots, m_GPSHelicopters, m_GPSTanks);

        if (m_GPSMiniMap)
            m_GPSMiniMap.Update(pos, yaw, m_GPSRadar, m_GPSBots, m_GPSHelicopters, m_GPSTanks);
    }

    //------------------------------------------------------------------------------------------------
    // Monta as linhas do HUD com os outros jogadores: "Nome  123 m  045 N",
    // ordenados do mais proximo ao mais distante (ate HUD_PLAYER_LINES).
    // Rumo relativo = bearing ate o jogador menos o rumo atual (N = -Z).
    protected void BuildPlayerLines(vector pos, float yaw, int localId, array<string> outLines)
    {
        PlayerManager pm = GetGame().GetPlayerManager();
        if (!pm)
            return;

        array<int> ids = new array<int>();
        pm.GetPlayers(ids);

        array<float> dists = new array<float>();
        array<string> texts = new array<string>();
        foreach (int pid : ids)
        {
            if (pid == localId)
                continue;

            IEntity ent = pm.GetPlayerControlledEntity(pid);
            if (!ent)
                continue;

            vector p = ent.GetOrigin();
            float dx = p[0] - pos[0];
            float dz = p[2] - pos[2];
            float dist = Math.Sqrt(dx * dx + dz * dz);
            float bearing = Math.Atan2(dx, -dz) * Math.RAD2DEG;
            float rel = GPS_Format.NormalizeHeading(bearing - yaw);

            string name = pm.GetPlayerName(pid);
            if (name == "")
                name = "JOGADOR";

            dists.Insert(dist);
            texts.Insert(string.Format("%1  %2 m  %3", name, (int)Math.Floor(dist), GPS_Format.Heading(rel)));
        }

        // Insertion sort por distancia (os mais proximos primeiro).
        for (int i = 1; i < dists.Count(); i++)
        {
            float d = dists[i];
            string t = texts[i];
            int j = i - 1;
            while (j >= 0 && dists[j] > d)
            {
                dists[j + 1] = dists[j];
                texts[j + 1] = texts[j];
                j--;
            }
            dists[j + 1] = d;
            texts[j + 1] = t;
        }

        for (int k = 0; k < texts.Count() && k < GPS_Config.HUD_PLAYER_LINES; k++)
            outLines.Insert(texts[k]);
    }

    //------------------------------------------------------------------------------------------------
    // Linha vermelha do HUD com os inimigos (NPCs hostis do radar): quantidade
    // e distancia/rumo do mais proximo. String vazia quando nao ha inimigo.
    protected string BuildEnemyInfo(vector pos, float yaw)
    {
        if (!m_GPSRadar)
            return "";

        int count = m_GPSRadar.Count();
        if (count <= 0)
            return "";

        float best = -1;
        float bestRel = 0;
        for (int i = 0; i < count; i++)
        {
            vector p = m_GPSRadar.Get(i);
            float dx = p[0] - pos[0];
            float dz = p[2] - pos[2];
            float dist = Math.Sqrt(dx * dx + dz * dz);
            if (best < 0 || dist < best)
            {
                best = dist;
                float bearing = Math.Atan2(dx, -dz) * Math.RAD2DEG;
                bestRel = GPS_Format.NormalizeHeading(bearing - yaw);
            }
        }

        return string.Format("INIMIGOS %1  PROX %2 m  %3", count, (int)Math.Floor(best), GPS_Format.Heading(bestRel));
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
        UnregisterCommands();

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
        m_bMiniMapEnabled = false;
        m_bInfiniteAmmo = false;
        m_bVehicleProtect = false;
        m_bDanceActive = false;
        m_fCommandCooldown = 0;
        m_fMiniMapReopen = 0;
        m_fMiniMapDelay = 8.0;
        m_GPSLastVehicle = null;
        m_fBotBoardRetry = 0;

    }
}
