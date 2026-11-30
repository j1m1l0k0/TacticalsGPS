//------------------------------------------------------------------------------------------------
// GPS_Helicopters.c
// Helicopteros de ataque spawnados pelo jogador e marcados no mapa/minimapa.
// Alterna entre o UH-1H gunship (EUA) e o Mi-8MT gunship (URSS).
//
// Spawn local por script puro (Resource.Load + SpawnEntityPrefab), sem GUID.
// O ResourceName completo vem do catalogo de entidades da faccao.
// O piloto IA entra no assento e so recebe o waypoint de voo quando toda a
// tripulacao estiver dentro da aeronave.
//------------------------------------------------------------------------------------------------

class GPS_Helicopters
{
    protected ref array<IEntity> m_aHelis;
    protected ref array<vector> m_aPositions;
    protected ref array<SCR_AIGroup> m_aCrewGroups;
    protected ref array<int> m_aExpectedCrew;
    protected ref array<bool> m_aFlightStarted;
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
        for (int i = 0; i < m_aHelis.Count(); i++)
        {
            IEntity heli = m_aHelis[i];
            if (!heli)
                continue;

            m_aPositions.Insert(heli.GetOrigin());

            // O piloto so comeca a voar depois que a tripulacao embarcou.
            if (i < m_aFlightStarted.Count() && !m_aFlightStarted[i] && IsCrewInside(heli, m_aExpectedCrew[i]))
            {
                if (i < m_aCrewGroups.Count() && m_aCrewGroups[i])
                    GPS_AICrew.DriveTo(m_aCrewGroups[i], heli.GetOrigin(), GPS_Config.HELI_WANDER_DISTANCE);
                m_aFlightStarted[i] = true;
            }
        }
    }

    //------------------------------------------------------------------------------------------------
    protected bool IsCrewInside(IEntity heli, int expected)
    {
        if (expected <= 0)
            return false;

        BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(
            heli.FindComponent(BaseCompartmentManagerComponent));
        if (!mgr)
            return false;

        int inside = 0;
        array<BaseCompartmentSlot> compartments = {};
        mgr.GetCompartments(compartments);
        foreach (BaseCompartmentSlot comp : compartments)
        {
            if (comp.GetOccupant())
                inside++;
        }

        return inside >= expected;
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
        m_aCrewGroups = new array<SCR_AIGroup>();
        m_aExpectedCrew = new array<int>();
        m_aFlightStarted = new array<bool>();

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

            // Piloto IA entra no assento; o grupo recebe o waypoint de voo
            // quando IsCrewInside() confirmar o embarque.
            SCR_AIGroup crewGroup;
            AIAgent pilot = GPS_AICrew.PutInVehicle(heli, pilotName, EAICompartmentType.Pilot, crewGroup);

            int expectedCrew = 0;
            if (pilot)
                expectedCrew = 1;

            m_aHelis.Insert(heli);
            m_aCrewGroups.Insert(crewGroup);
            m_aExpectedCrew.Insert(expectedCrew);
            m_aFlightStarted.Insert(false);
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
        m_aCrewGroups = null;
        m_aExpectedCrew = null;
        m_aFlightStarted = null;
        m_bSpawned = false;
    }
}
