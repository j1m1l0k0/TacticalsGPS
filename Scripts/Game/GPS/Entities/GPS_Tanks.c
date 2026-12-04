//------------------------------------------------------------------------------------------------
// GPS_Tanks.c
// Blindados spawnados pelo jogador e marcados no mapa/minimapa.
//
// O spawn e as ordens rodam no SERVIDOR (RPC do GPS_PlayerController): IA
// spawnada no cliente nao e simulada e fica parada.
//
// Cada blindado recebe um MOTORISTA TATICO: o soldado IA entra no assento de
// motorista e conduz o veiculo atras do jogador, parando quando chega perto.
// O cliente apenas pede a ordem quando o jogador se afasta.
//------------------------------------------------------------------------------------------------

class GPS_Tanks
{
    protected ref array<RplId> m_aTankIds;
    protected ref array<RplId> m_aGroupIds;
    protected ref array<IEntity> m_aTanks;
    protected ref array<vector> m_aPositions;
    protected ref array<vector> m_aOrderTarget;
    protected ref array<float> m_aOrderTimer;
    protected ref array<bool> m_aPlayerDriving;
    // Temporizador de reembarque do motorista IA (-1 = inativo): depois que o
    // jogador devolve o veiculo, o motorista ejetado precisa voltar ao assento.
    protected ref array<float> m_aReboardTimer;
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
    void Update(IEntity player, float dt)
    {
        Resolve();

        if (!m_aPositions)
            m_aPositions = new array<vector>();
        m_aPositions.Clear();

        for (int i = 0; i < m_aTanks.Count(); i++)
        {
            IEntity tank = m_aTanks[i];
            if (!tank)
                continue;

            m_aPositions.Insert(tank.GetOrigin());
            UpdateDriverOrder(i, player, dt);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void Resolve()
    {
        if (!m_aTanks)
            m_aTanks = new array<IEntity>();

        m_aTanks.Clear();
        if (!m_aTankIds)
            return;

        foreach (RplId id : m_aTankIds)
            m_aTanks.Insert(GPS_AICrew.ResolveEntity(id));
    }

    //------------------------------------------------------------------------------------------------
    // Motorista tatico: dirige o blindado ate o jogador e para a 25 m.
    protected void UpdateDriverOrder(int index, IEntity player, float dt)
    {
        if (!player || index < 0 || index >= m_aTanks.Count())
            return;
        if (!m_aGroupIds || index >= m_aGroupIds.Count())
            return;

        IEntity tank = m_aTanks[index];
        if (!tank)
            return;

        RplId groupId = m_aGroupIds[index];
        if (!groupId || !groupId.IsValid())
            return;

        if (!m_aPlayerDriving)
            m_aPlayerDriving = new array<bool>();
        while (m_aPlayerDriving.Count() <= index)
            m_aPlayerDriving.Insert(false);
        if (!m_aReboardTimer)
            m_aReboardTimer = new array<float>();
        while (m_aReboardTimer.Count() <= index)
            m_aReboardTimer.Insert(-1);

        // So o assento de MOTORISTA interfere: se o jogador entrar como
        // atirador/passageiro, o motorista IA continua seguindo. Quando o
        // jogador assume a direcao, avisa o servidor para liberar a tripulacao
        // ejetada e nao envia mais ordens a este grupo.
        if (GPS_AICrew.IsPlayerDriving(tank, player))
        {
            if (m_aPlayerDriving[index])
                return;

            m_aPlayerDriving[index] = true;
            m_aReboardTimer[index] = -1; // cancela reembarque pendente
            if (m_Controller)
                m_Controller.RequestVehicleTakeover(groupId);
            return;
        }

        // Jogador estava dirigindo e desembarcou: o motorista IA foi ejetado
        // quando ele assumiu, entao pede para ele voltar ao assento antes das
        // ordens de seguir (sem isso o blindado fica parado para sempre).
        if (m_aPlayerDriving[index])
        {
            m_aPlayerDriving[index] = false;
            RequestReboard(index, groupId, tank);
            return;
        }

        // Reforca o reembarque enquanto o assento do motorista ficar vazio.
        if (m_aReboardTimer[index] >= 0)
        {
            if (!GPS_AICrew.IsCrewOccupying(tank, player))
            {
                m_aReboardTimer[index] = m_aReboardTimer[index] - dt;
                if (m_aReboardTimer[index] <= 0)
                    RequestReboard(index, groupId, tank);
                return;
            }

            // Motorista de volta ao assento: retoma o ciclo normal de seguir.
            m_aReboardTimer[index] = -1;
        }

        if (!m_aOrderTimer)
            m_aOrderTimer = new array<float>();
        if (index >= m_aOrderTimer.Count())
            m_aOrderTimer.Insert(0);

        if (m_aOrderTimer[index] > 0)
        {
            m_aOrderTimer[index] = m_aOrderTimer[index] - dt;
            return;
        }

        vector tankPos = tank.GetOrigin();
        vector target = player.GetOrigin();

        float dx = target[0] - tankPos[0];
        float dz = target[2] - tankPos[2];
        float dist = Math.Sqrt(dx * dx + dz * dz);

        // Ja esta perto: fica parado.
        if (dist <= GPS_Config.TANK_FOLLOW_DISTANCE)
            return;

        if (!m_aOrderTarget)
            m_aOrderTarget = new array<vector>();
        if (index >= m_aOrderTarget.Count())
            m_aOrderTarget.Insert(tankPos);

        // Evita reenviar a mesma ordem enquanto o jogador nao se afastar.
        vector last = m_aOrderTarget[index];
        float lx = target[0] - last[0];
        float lz = target[2] - last[2];
        if (Math.Sqrt(lx * lx + lz * lz) < GPS_Config.TANK_FOLLOW_REFRESH_DISTANCE)
        {
            m_aOrderTimer[index] = GPS_Config.TANK_FOLLOW_INTERVAL;
            return;
        }

        if (m_Controller)
            m_Controller.RequestTankMove(groupId, target);

        m_aOrderTarget[index] = target;
        m_aOrderTimer[index] = GPS_Config.TANK_FOLLOW_INTERVAL;
    }

    //------------------------------------------------------------------------------------------------
    // Pede ao servidor o reembarque do motorista IA e arma o temporizador de
    // reforco (a IA pode estar longe ou ocupada; a ordem e reenviada ate o
    // assento ser ocupado de novo).
    protected void RequestReboard(int index, RplId groupId, IEntity tank)
    {
        m_aReboardTimer[index] = GPS_Config.TANK_REBOARD_RETRY;

        RplComponent tankRpl = RplComponent.Cast(tank.FindComponent(RplComponent));
        if (!tankRpl || !m_Controller)
            return;

        m_Controller.RequestCrewReboard(groupId, tankRpl.Id());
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
        m_aTankIds = new array<RplId>();
        m_aGroupIds = new array<RplId>();
        m_aTanks = new array<IEntity>();
        m_aPositions = new array<vector>();
        m_aOrderTarget = new array<vector>();
        m_aOrderTimer = new array<float>();
        m_aPlayerDriving = new array<bool>();
        m_aReboardTimer = new array<float>();

        if (m_Controller)
            m_Controller.RequestTanksSpawn();

        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Chamado no cliente quando o servidor responde com os IDs replicados.
    void ApplySpawn(array<RplId> tankIds, array<RplId> groupIds)
    {
        m_aTankIds = tankIds;
        m_aGroupIds = groupIds;
        m_bSpawned = m_aTankIds && m_aTankIds.Count() > 0;

        m_aPlayerDriving = new array<bool>();
        m_aReboardTimer = new array<float>();
        int count = 0;
        if (m_aTankIds)
            count = m_aTankIds.Count();
        for (int i = 0; i < count; i++)
        {
            m_aPlayerDriving.Insert(false);
            m_aReboardTimer.Insert(-1);
        }

        Resolve();
        Update(null, 0);
    }

    //------------------------------------------------------------------------------------------------
    protected ResourceName GetPrefab(int index)
    {
        if (index == 0)
            return GPS_PrefabResolver.Resolve(GPS_Config.TANK_FACTION_1, GPS_Config.TANK_PREFAB_1);
        if (index == 1)
            return GPS_PrefabResolver.Resolve(GPS_Config.TANK_FACTION_2, GPS_Config.TANK_PREFAB_2);
        return GPS_PrefabResolver.Resolve(GPS_Config.TANK_FACTION_3, GPS_Config.TANK_PREFAB_3);
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: spawna os blindados e o motorista tatico de cada um.
    static void ServerSpawn(int playerId, out array<RplId> tankIds, out array<RplId> groupIds)
    {
        tankIds = {};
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

        for (int i = 0; i < GPS_Config.TANK_COUNT; i++)
        {
            ResourceName prefab = GetPrefabStatic(i);
            if (prefab == "")
                continue;

            Resource tankRes = GPS_Resources.Get(prefab);
            if (!tankRes || !tankRes.IsValid())
                continue;

            float ang = (i * (360.0 / GPS_Config.TANK_COUNT)) * Math.DEG2RAD;
            float r = GPS_Config.TANK_SPAWN_RADIUS;
            float x = origin[0] + Math.Cos(ang) * r;
            float z = origin[2] + Math.Sin(ang) * r;
            float y = origin[1];
            if (world)
                y = world.GetSurfaceY(x, z) + GPS_Config.TANK_SPAWN_HEIGHT_OFFSET;

            EntitySpawnParams params = new EntitySpawnParams();
            params.TransformMode = ETransformMode.WORLD;
            vector spawnPos = { x, y, z };
            params.Transform[3] = spawnPos;

            IEntity tank = GetGame().SpawnEntityPrefab(tankRes, world, params);
            if (!tank)
                continue;

            RplComponent tankRpl = RplComponent.Cast(tank.FindComponent(RplComponent));
            if (!tankRpl)
                continue;

            // Munição infinita (Numpad7) também vale para este blindado.
            GPS_InfiniteAmmo.TrackVehicle(tank);

            // Combustível/antidano infinitos (Numpad5) também.
            GPS_VehicleProtection.TrackVehicle(tank);

            // Motorista tatico no assento. O waypoint de seguir e emitido
            // pelo cliente quando o jogador se afastar.
            SCR_AIGroup crewGroup;
            GPS_AICrew.PutInVehicle(tank, GPS_Config.TANK_DRIVER_PREFAB, EAICompartmentType.Pilot, faction, crewGroup);

            RplId crewId = RplId.Invalid();
            if (crewGroup)
            {
                RplComponent crewRpl = RplComponent.Cast(crewGroup.FindComponent(RplComponent));
                if (crewRpl)
                    crewId = crewRpl.Id();
            }

            tankIds.Insert(tankRpl.Id());
            groupIds.Insert(crewId);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static ResourceName GetPrefabStatic(int index)
    {
        if (index == 0)
            return GPS_PrefabResolver.Resolve(GPS_Config.TANK_FACTION_1, GPS_Config.TANK_PREFAB_1);
        if (index == 1)
            return GPS_PrefabResolver.Resolve(GPS_Config.TANK_FACTION_2, GPS_Config.TANK_PREFAB_2);
        return GPS_PrefabResolver.Resolve(GPS_Config.TANK_FACTION_3, GPS_Config.TANK_PREFAB_3);
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        m_aTankIds = null;
        m_aGroupIds = null;
        m_aTanks = null;
        m_aPositions = null;
        m_aOrderTarget = null;
        m_aOrderTimer = null;
        m_aPlayerDriving = null;
        m_aReboardTimer = null;
        m_Controller = null;
        m_bSpawned = false;
    }
}
