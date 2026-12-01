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
        if (m_aFlightStarted[index])
            return;

        if (!m_aPlayerPiloting)
            m_aPlayerPiloting = new array<bool>();
        while (m_aPlayerPiloting.Count() <= index)
            m_aPlayerPiloting.Insert(false);

        // Jogador no assento de PILOTO: ele assume o controle. Nao ha decolagem
        // automatica nem ordem ao grupo; avisa o servidor para liberar a
        // tripulacao IA que foi ejetada e nao fica parada fora.
        if (GPS_AICrew.IsPlayerDriving(heli, player))
        {
            if (m_aPlayerPiloting[index])
                return;

            m_aPlayerPiloting[index] = true;
            m_aFlightStarted[index] = true;

            if (index < m_aGroupIds.Count())
            {
                RplId groupId = m_aGroupIds[index];
                if (groupId && groupId.IsValid() && m_Controller)
                    m_Controller.RequestVehicleTakeover(groupId);
            }
            return;
        }
        m_aPlayerPiloting[index] = false;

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
        int count = 0;
        if (m_aHeliIds)
            count = m_aHeliIds.Count();
        for (int i = 0; i < count; i++)
        {
            m_aBoardedTimer.Insert(-1);
            m_aBoardWait.Insert(0);
            m_aFlightStarted.Insert(false);
            m_aPlayerPiloting.Insert(false);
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

            Resource heliRes = Resource.Load(prefabName);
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
        m_Controller = null;
        m_bSpawned = false;
    }
}
