//------------------------------------------------------------------------------------------------
// GPS_Helicopters.c
// Helicopteros de ataque spawnados pelo jogador e marcados no mapa/minimapa.
// Alterna entre o UH-1H gunship (EUA) e o Mi-8MT gunship (URSS).
//
// O spawn e as ordens rodam no SERVIDOR (RPC do GPS_PlayerController): IA
// spawnada no cliente nao e simulada e fica parada.
//
// O piloto IA ocupa o assento e espera. Quando o JOGADOR embarca, o cliente
// aguarda HELI_TAKEOFF_DELAY segundos (tempo para os soldados do grupo
// embarcarem tambem) e pede ao servidor para decolar.
//------------------------------------------------------------------------------------------------

class GPS_Helicopters
{
    protected ref array<RplId> m_aHeliIds;
    protected ref array<RplId> m_aGroupIds;
    protected ref array<IEntity> m_aHelis;
    protected ref array<vector> m_aPositions;
    protected ref array<float> m_aBoardedTimer;
    protected ref array<float> m_aBoardWait;
    protected ref array<bool> m_aFlightStarted;
    protected ref array<bool> m_aPlayerPiloting;
    // Temporizador de reembarque do piloto IA (-1 = inativo): depois que o
    // jogador devolve o helicoptero, o piloto ejetado precisa voltar ao assento.
    protected ref array<float> m_aReboardTimer;
    // Objetivo marcado no mapa: ultimo alvo enviado ao servidor e temporizador
    // da proxima verificacao do marcador do jogador.
    protected ref array<vector> m_aObjectiveTarget;
    protected ref array<float> m_aObjectiveTimer;
    protected SCR_PlayerController m_Controller;
    protected bool m_bSpawned;

    //------------------------------------------------------------------------------------------------
    void SetController(SCR_PlayerController controller)
    {
        m_Controller = controller;
    }

    //------------------------------------------------------------------------------------------------
    bool IsSpawned()
    {
        return m_bSpawned;
    }

    //------------------------------------------------------------------------------------------------
    int Count()
    {
        if (!m_aPositions)
            return 0;
        return m_aPositions.Count();
    }

    //------------------------------------------------------------------------------------------------
    vector Get(int index)
    {
        if (!m_aPositions || index < 0 || index >= m_aPositions.Count())
            return { 0, 0, 0 };
        return m_aPositions[index];
    }

    //------------------------------------------------------------------------------------------------
    void Update(IEntity player, float dt, GPS_Bots bots = null)
    {
        Resolve();

        if (!m_aPositions)
            m_aPositions = new array<vector>();
        m_aPositions.Clear();

        for (int i = 0; i < m_aHelis.Count(); i++)
        {
            IEntity heli = m_aHelis[i];
            if (!heli)
                continue;

            m_aPositions.Insert(heli.GetOrigin());
            UpdateTakeoff(i, heli, player, dt, bots);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void Resolve()
    {
        if (!m_aHelis)
            m_aHelis = new array<IEntity>();

        m_aHelis.Clear();
        if (!m_aHeliIds)
            return;

        foreach (RplId id : m_aHeliIds)
            m_aHelis.Insert(GPS_AICrew.ResolveEntity(id));
    }

    //------------------------------------------------------------------------------------------------
    // So decola depois que o jogador embarca (e a tripulacao tem tempo de entrar).
    protected void UpdateTakeoff(int index, IEntity heli, IEntity player, float dt, GPS_Bots bots)
    {
        if (index < 0 || index >= m_aFlightStarted.Count())
            return;

        if (!m_aPlayerPiloting)
            m_aPlayerPiloting = new array<bool>();
        while (m_aPlayerPiloting.Count() <= index)
            m_aPlayerPiloting.Insert(false);
        if (!m_aReboardTimer)
            m_aReboardTimer = new array<float>();
        while (m_aReboardTimer.Count() <= index)
            m_aReboardTimer.Insert(-1);

        // Jogador no assento de PILOTO: ele assume o controle. Nao ha decolagem
        // automatica nem ordem ao grupo; avisa o servidor para liberar a
        // tripulacao IA que foi ejetada e nao fica parada fora.
        if (GPS_AICrew.IsPlayerDriving(heli, player))
        {
            if (m_aPlayerPiloting[index])
                return;

            m_aPlayerPiloting[index] = true;
            m_aFlightStarted[index] = true;
            m_aReboardTimer[index] = -1; // cancela reembarque pendente

            if (index < m_aGroupIds.Count())
            {
                RplId groupId = m_aGroupIds[index];
                if (groupId && groupId.IsValid() && m_Controller)
                    m_Controller.RequestVehicleTakeover(groupId);
            }
            return;
        }

        // Jogador estava pilotando e desembarcou: o piloto IA foi ejetado
        // quando ele assumiu, entao pede para ele voltar ao assento.
        if (m_aPlayerPiloting[index])
        {
            m_aPlayerPiloting[index] = false;
            RequestReboard(index, heli);
            return;
        }

        // Reforca o reembarque enquanto o assento do piloto ficar vazio. Quando
        // ele volta, retoma o voo: o jogador devolveu o controle e pode ter
        // desembarcado, entao o piloto segue para o objetivo marcado (ou mantem
        // a posicao se nao houver marcador).
        if (m_aReboardTimer[index] >= 0)
        {
            if (!GPS_AICrew.IsCrewOccupying(heli, player))
            {
                m_aReboardTimer[index] = m_aReboardTimer[index] - dt;
                if (m_aReboardTimer[index] <= 0)
                    RequestReboard(index, heli);
                return;
            }

            m_aReboardTimer[index] = -1;
            m_aFlightStarted[index] = true;
            m_aBoardedTimer[index] = -1;
            if (index < m_aBoardWait.Count())
                m_aBoardWait[index] = 0;
            // Novo voo: a ordem anterior para o objetivo foi limpa junto com os
            // waypoints, entao o alvo sera reenviado na proxima verificacao.
            if (m_aObjectiveTarget && index < m_aObjectiveTarget.Count())
                m_aObjectiveTarget[index] = { 0, 0, 0 };
            if (m_aObjectiveTimer && index < m_aObjectiveTimer.Count())
                m_aObjectiveTimer[index] = 0;
        }

        // Voo normal ja iniciado: mantem o piloto indo ate o objetivo marcado.
        if (m_aFlightStarted[index])
        {
            UpdateObjective(index, heli, player, dt);
            return;
        }

        if (!IsPlayerInside(heli, player))
        {
            m_aBoardedTimer[index] = -1;
            if (index < m_aBoardWait.Count())
                m_aBoardWait[index] = 0;
            return;
        }

        // Espera os soldados do grupo entrarem antes de decolar. O limite
        // HELI_BOARD_MAX_WAIT evita que o helicoptero fique preso no chao
        // quando algum soldado nao consegue chegar.
        if (bots && bots.IsSpawned() && !bots.AllBotsInside(heli))
        {
            if (index < m_aBoardWait.Count())
            {
                m_aBoardWait[index] = m_aBoardWait[index] + dt;
                if (m_aBoardWait[index] < GPS_Config.HELI_BOARD_MAX_WAIT)
                    return;
            }
        }

        if (m_aBoardedTimer[index] < 0)
            m_aBoardedTimer[index] = GPS_Config.HELI_TAKEOFF_DELAY;
        else if (m_aBoardedTimer[index] > 0)
            m_aBoardedTimer[index] = m_aBoardedTimer[index] - dt;

        if (m_aBoardedTimer[index] > 0)
            return;

        if (index < m_aGroupIds.Count())
        {
            RplId groupId = m_aGroupIds[index];
            if (groupId && groupId.IsValid())
            {
                if (m_Controller)
                    m_Controller.RequestHeliTakeoff(groupId);
            }
        }

        m_aFlightStarted[index] = true;
    }

    //------------------------------------------------------------------------------------------------
    // Mantem o piloto IA voando ate o objetivo marcado pelo jogador no mapa.
    // O marcador e lido no cliente (SCR_MapMarkerManagerComponent) e enviado ao
    // servidor por RPC; a ordem so e refeita quando o alvo muda de verdade, para
    // nao recriar o waypoint a cada tick.
    protected void UpdateObjective(int index, IEntity heli, IEntity player, float dt)
    {
        if (!m_aObjectiveTimer)
            m_aObjectiveTimer = new array<float>();
        while (m_aObjectiveTimer.Count() <= index)
            m_aObjectiveTimer.Insert(0);
        if (!m_aObjectiveTarget)
            m_aObjectiveTarget = new array<vector>();
        while (m_aObjectiveTarget.Count() <= index)
            m_aObjectiveTarget.Insert({ 0, 0, 0 });

        m_aObjectiveTimer[index] = m_aObjectiveTimer[index] - dt;
        if (m_aObjectiveTimer[index] > 0)
            return;
        m_aObjectiveTimer[index] = GPS_Config.HELI_OBJECTIVE_INTERVAL;

        vector target;
        if (!GetMarkedObjective(player, heli, target))
            return;

        // So reordena se o alvo se moveu o suficiente (ou se e a primeira vez).
        if (vector.DistanceSqXZ(m_aObjectiveTarget[index], target) < GPS_Config.HELI_OBJECTIVE_REFRESH * GPS_Config.HELI_OBJECTIVE_REFRESH)
            return;

        m_aObjectiveTarget[index] = target;

        if (!m_aGroupIds || index >= m_aGroupIds.Count())
            return;

        RplId groupId = m_aGroupIds[index];
        if (!groupId || !groupId.IsValid() || !m_Controller)
            return;

        m_Controller.RequestHeliObjective(groupId, target);
        Print("GPS HELI: piloto IA indo ate o objetivo marcado.");
    }

    //------------------------------------------------------------------------------------------------
    // Le o marcador de mapa mais proximo do jogador (custom, militar ou de
    // reconhecimento) e devolve a posicao de voo sobre ele. Marcadores de outro
    // jogador sao ignorados. Sem marcador, devolve false e o voo segue o rumo
    // aleatorio da decolagem.
    protected bool GetMarkedObjective(IEntity player, IEntity heli, out vector target)
    {
        target = { 0, 0, 0 };

        SCR_MapMarkerManagerComponent markerMgr = SCR_MapMarkerManagerComponent.GetInstance();
        if (!markerMgr)
            return false;

        PlayerController controller = GetGame().GetPlayerController();
        if (!controller)
            return false;

        int localId = controller.GetPlayerId();
        vector nearOrigin = { 0, 0, 0 };
        if (player)
            nearOrigin = player.GetOrigin();
        else if (heli)
            nearOrigin = heli.GetOrigin();

        SCR_MapMarkerBase best = null;
        float bestDistSq = float.MAX;

        array<SCR_MapMarkerBase> markers = new array<SCR_MapMarkerBase>();
        foreach (SCR_MapMarkerBase active : markerMgr.GetStaticMarkers())
            markers.Insert(active);
        // Marcadores fora do quadro visivel do mapa ficam desabilitados (nao
        // desenhados), mas continuam validos como objetivo.
        foreach (SCR_MapMarkerBase disabled : markerMgr.GetDisabledMarkers())
            markers.Insert(disabled);
        foreach (SCR_MapMarkerBase marker : markers)
        {
            if (!marker)
                continue;
            if (marker.GetMarkerOwnerID() != localId)
                continue;

            SCR_EMapMarkerType type = marker.GetType();
            if (type != SCR_EMapMarkerType.PLACED_CUSTOM
                && type != SCR_EMapMarkerType.PLACED_MILITARY
                && type != SCR_EMapMarkerType.PLACED_RECON)
                continue;

            int worldPos[2];
            marker.GetWorldPos(worldPos);
            vector markerPos = { worldPos[0], 0, worldPos[1] };

            float distSq = vector.DistanceSqXZ(nearOrigin, markerPos);
            if (distSq >= bestDistSq)
                continue;

            bestDistSq = distSq;
            best = marker;
        }

        if (!best)
            return false;

        int pos[2];
        best.GetWorldPos(pos);

        float y = 0;
        BaseWorld world = GetGame().GetWorld();
        if (world)
            y = world.GetSurfaceY(pos[0], pos[1]) + GPS_Config.HELI_OBJECTIVE_ALTITUDE;

        target = { pos[0], y, pos[1] };
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Pede ao servidor o reembarque do piloto IA e arma o temporizador de
    // reforco ate o assento ser ocupado de novo.
    protected void RequestReboard(int index, IEntity heli)
    {
        m_aReboardTimer[index] = GPS_Config.HELI_REBOARD_RETRY;

        if (!m_aGroupIds || index >= m_aGroupIds.Count())
            return;

        RplId groupId = m_aGroupIds[index];
        if (!groupId || !groupId.IsValid())
            return;

        RplComponent heliRpl = RplComponent.Cast(heli.FindComponent(RplComponent));
        if (!heliRpl || !m_Controller)
            return;

        m_Controller.RequestCrewReboard(groupId, heliRpl.Id());
    }

    //------------------------------------------------------------------------------------------------
    protected bool IsPlayerInside(IEntity heli, IEntity player)
    {
        if (!player)
            return false;

        ChimeraCharacter character = ChimeraCharacter.Cast(player);
        if (!character)
            return false;

        CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
        if (!access)
            return false;

        return access.GetVehicleIn(character) == heli;
    }

    //------------------------------------------------------------------------------------------------
    // Chamado no cliente. Apenas pede o spawn ao servidor.
    bool Spawn(IEntity player)
    {
        if (m_bSpawned)
            return true;
        if (!player)
            return false;

        m_bSpawned = true;
        m_aHeliIds = new array<RplId>();
        m_aGroupIds = new array<RplId>();
        m_aHelis = new array<IEntity>();
        m_aPositions = new array<vector>();
        m_aBoardedTimer = new array<float>();
        m_aBoardWait = new array<float>();
        m_aFlightStarted = new array<bool>();
        m_aPlayerPiloting = new array<bool>();
        m_aReboardTimer = new array<float>();
        m_aObjectiveTarget = new array<vector>();
        m_aObjectiveTimer = new array<float>();

        if (m_Controller)
            m_Controller.RequestHelisSpawn();

        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Chamado no cliente quando o servidor responde com os IDs replicados.
    void ApplySpawn(array<RplId> heliIds, array<RplId> groupIds)
    {
        m_aHeliIds = heliIds;
        m_aGroupIds = groupIds;
        m_bSpawned = m_aHeliIds && m_aHeliIds.Count() > 0;

        // Reinicia os temporizadores de decolagem para a quantidade recebida.
        m_aBoardedTimer = new array<float>();
        m_aBoardWait = new array<float>();
        m_aFlightStarted = new array<bool>();
        m_aPlayerPiloting = new array<bool>();
        m_aReboardTimer = new array<float>();
        m_aObjectiveTarget = new array<vector>();
        m_aObjectiveTimer = new array<float>();
        int count = 0;
        if (m_aHeliIds)
            count = m_aHeliIds.Count();
        for (int i = 0; i < count; i++)
        {
            m_aBoardedTimer.Insert(-1);
            m_aBoardWait.Insert(0);
            m_aFlightStarted.Insert(false);
            m_aPlayerPiloting.Insert(false);
            m_aReboardTimer.Insert(-1);
            m_aObjectiveTarget.Insert({ 0, 0, 0 });
            m_aObjectiveTimer.Insert(0);
        }

        Resolve();
        Update(null, 0);
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: spawna os helicopteros e o piloto IA de cada um.
    static void ServerSpawn(int playerId, out array<RplId> heliIds, out array<RplId> groupIds)
    {
        heliIds = {};
        groupIds = {};

        if (playerId < 1)
            return;

        IEntity player = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
        if (!player)
            return;

        Faction faction = null;
        SCR_ChimeraCharacter playerChar = SCR_ChimeraCharacter.Cast(player);
        if (playerChar)
            faction = playerChar.GetFaction();

        vector origin = player.GetOrigin();
        BaseWorld world = GetGame().GetWorld();

        for (int i = 0; i < GPS_Config.HELI_COUNT; i++)
        {
            // Par = UH-1H gunship (EUA), impar = Mi-8MT gunship (URSS).
            string factionKey = "US";
            string fileName = GPS_Config.HELI_PREFAB_US;
            ResourceName pilotName = GPS_Config.HELI_PILOT_PREFAB_US;
            if (i % 2 != 0)
            {
                factionKey = "USSR";
                fileName = GPS_Config.HELI_PREFAB_USSR;
                pilotName = GPS_Config.HELI_PILOT_PREFAB_USSR;
            }

            ResourceName prefabName = GPS_PrefabResolver.Resolve(factionKey, fileName);
            if (prefabName == "")
                continue;

            Resource heliRes = GPS_Resources.Get(prefabName);
            if (!heliRes || !heliRes.IsValid())
                continue;

            float ang = (i * (360.0 / GPS_Config.HELI_COUNT)) * Math.DEG2RAD;
            float r = GPS_Config.HELI_SPAWN_RADIUS;
            float x = origin[0] + Math.Cos(ang) * r;
            float z = origin[2] + Math.Sin(ang) * r;
            float y = origin[1];
            if (world)
                y = world.GetSurfaceY(x, z) + GPS_Config.HELI_SPAWN_HEIGHT_OFFSET;

            EntitySpawnParams params = new EntitySpawnParams();
            params.TransformMode = ETransformMode.WORLD;
            vector spawnPos = { x, y, z };
            params.Transform[3] = spawnPos;

            IEntity heli = GetGame().SpawnEntityPrefab(heliRes, world, params);
            if (!heli)
                continue;

            RplComponent heliRpl = RplComponent.Cast(heli.FindComponent(RplComponent));
            if (!heliRpl)
                continue;

            // Munição infinita (Numpad7) também vale para este helicóptero.
            GPS_InfiniteAmmo.TrackVehicle(heli);

            // Combustível/antidano infinitos (Numpad5) também.
            GPS_VehicleProtection.TrackVehicle(heli);

            // Piloto IA entra no assento e aguarda o jogador embarcar.
            SCR_AIGroup crewGroup;
            GPS_AICrew.PutInVehicle(heli, pilotName, EAICompartmentType.Pilot, faction, crewGroup);

            RplId crewId = RplId.Invalid();
            if (crewGroup)
            {
                RplComponent crewRpl = RplComponent.Cast(crewGroup.FindComponent(RplComponent));
                if (crewRpl)
                    crewId = crewRpl.Id();
            }

            heliIds.Insert(heliRpl.Id());
            groupIds.Insert(crewId);
        }
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        m_aHeliIds = null;
        m_aGroupIds = null;
        m_aHelis = null;
        m_aPositions = null;
        m_aBoardedTimer = null;
        m_aBoardWait = null;
        m_aFlightStarted = null;
        m_aPlayerPiloting = null;
        m_aReboardTimer = null;
        m_aObjectiveTarget = null;
        m_aObjectiveTimer = null;
        m_Controller = null;
        m_bSpawned = false;
    }
}
