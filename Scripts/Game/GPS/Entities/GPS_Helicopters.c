//------------------------------------------------------------------------------------------------
// GPS_Helicopters.c
// Helicopteros spawnados pelo jogador e marcados no mapa/minimapa.
//
// Spawn local por script puro (Resource.Load + SpawnEntityPrefab), sem GUID.
// As posicoes sao relidas a cada tick para os marcadores acompanharem o veiculo.
//------------------------------------------------------------------------------------------------

class GPS_Helicopters
{
    protected ref array<IEntity> m_aHelis;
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
        foreach (IEntity heli : m_aHelis)
        {
            if (heli)
                m_aPositions.Insert(heli.GetOrigin());
        }
    }

    //------------------------------------------------------------------------------------------------
    bool Spawn(IEntity player)
    {
        if (m_bSpawned)
            return true;
        if (!player)
            return false;

        m_aHelis = new array<IEntity>();
        m_aPositions = new array<vector>();

        Resource heliRes = Resource.Load(GPS_Config.HELI_PREFAB);
        if (!heliRes || !heliRes.IsValid())
            return false;

        vector origin = player.GetOrigin();
        BaseWorld world = GetGame().GetWorld();

        for (int i = 0; i < GPS_Config.HELI_COUNT; i++)
        {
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

            // Piloto IA ativo: reserva o assento de piloto e entra no veiculo.
            GPS_AICrew.PutInVehicle(heli, GPS_Config.HELI_PILOT_PREFAB, EAICompartmentType.Pilot);

            m_aHelis.Insert(heli);
        }

        m_bSpawned = true;
        Update();
        return m_aHelis.Count() > 0;
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        m_aHelis = null;
        m_aPositions = null;
        m_bSpawned = false;
    }
}
