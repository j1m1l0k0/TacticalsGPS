//------------------------------------------------------------------------------------------------
// GPS_Helicopters.c
// Helicopteros de ataque spawnados pelo jogador e marcados no mapa/minimapa.
// Alterna entre o UH-1H gunship (EUA) e o Mi-8MT gunship (URSS).
//
// Spawn local por script puro (Resource.Load + SpawnEntityPrefab), sem GUID.
// Os prefabs de veiculo precisam do ResourceName completo (com GUID). Em vez de
// fixar GUIDs no codigo, resolvemos o nome pelo catalogo de entidades da faccao
// (US.conf / USSR.conf), que ja traz o ResourceName completo.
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
    // Resolve o ResourceName completo (com GUID) de um veiculo pelo nome do arquivo.
    // Procura primeiro no catalogo da faccao e depois no catalogo geral.
    protected static ResourceName ResolveVehiclePrefab(string factionKey, string fileName)
    {
        SCR_EntityCatalogManagerComponent mgr = SCR_EntityCatalogManagerComponent.GetInstance();
        if (!mgr)
            return "";

        SCR_EntityCatalog catalog = mgr.GetFactionEntityCatalogOfType(EEntityCatalogType.VEHICLE, factionKey, false);
        if (catalog)
        {
            ResourceName found = FindInCatalog(catalog, fileName);
            if (found != "")
                return found;
        }

        SCR_EntityCatalog general = mgr.GetEntityCatalogOfType(EEntityCatalogType.VEHICLE, false);
        if (general)
            return FindInCatalog(general, fileName);

        return "";
    }

    //------------------------------------------------------------------------------------------------
    protected static ResourceName FindInCatalog(SCR_EntityCatalog catalog, string fileName)
    {
        array<SCR_EntityCatalogEntry> entries = {};
        catalog.GetEntityList(entries);

        foreach (SCR_EntityCatalogEntry entry : entries)
        {
            ResourceName prefab = entry.GetPrefab();
            if (prefab == "")
                continue;

            // O ResourceName vem no formato {GUID}Caminho/Arquivo.et.
            int slash = prefab.LastIndexOf("/");
            if (slash < 0)
                continue;

            string name = prefab.Substring(slash + 1, prefab.Length() - slash - 1);
            if (name == fileName)
                return prefab;
        }

        return "";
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

            ResourceName prefabName = ResolveVehiclePrefab(factionKey, fileName);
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

            // Piloto IA ativo: reserva o assento de piloto e entra no veiculo.
            GPS_AICrew.PutInVehicle(heli, pilotName, EAICompartmentType.Pilot);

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
