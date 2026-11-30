//------------------------------------------------------------------------------------------------
// GPS_Tanks.c
// Blindados spawnados pelo jogador e marcados no mapa/minimapa.
//
// Spawn local por script puro (Resource.Load + SpawnEntityPrefab), sem GUID.
// O ResourceName completo vem do catalogo de entidades da faccao, pois os
// veiculos blindados do vanilla exigem GUID para spawnar.
//
// Os blindados nascem em volta do jogador e ficam PARADOS: o motorista IA
// apenas ocupa o assento, sem waypoint de movimento.
//------------------------------------------------------------------------------------------------

class GPS_Tanks
{
    protected ref array<IEntity> m_aTanks;
    protected ref array<vector> m_aPositions;
    protected bool m_bSpawned;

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
    void Update()
    {
        if (!m_aPositions)
            return;

        m_aPositions.Clear();
        foreach (IEntity tank : m_aTanks)
        {
            if (tank)
                m_aPositions.Insert(tank.GetOrigin());
        }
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
    bool Spawn(IEntity player)
    {
        if (m_bSpawned)
            return true;
        if (!player)
            return false;

        m_aTanks = new array<IEntity>();
        m_aPositions = new array<vector>();

        vector origin = player.GetOrigin();
        BaseWorld world = GetGame().GetWorld();

        for (int i = 0; i < GPS_Config.TANK_COUNT; i++)
        {
            ResourceName prefab = GetPrefab(i);
            Resource tankRes = Resource.Load(prefab);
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

            // Motorista IA apenas ocupa o assento. Sem waypoint, o blindado
            // permanece parado ao lado do jogador.
            SCR_AIGroup crewGroup;
            GPS_AICrew.PutInVehicle(tank, GPS_Config.TANK_DRIVER_PREFAB, EAICompartmentType.Pilot, crewGroup);

            m_aTanks.Insert(tank);
        }

        m_bSpawned = true;
        Update();
        return m_aTanks.Count() > 0;
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        m_aTanks = null;
        m_aPositions = null;
        m_bSpawned = false;
    }
}
