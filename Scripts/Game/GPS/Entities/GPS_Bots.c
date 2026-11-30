//------------------------------------------------------------------------------------------------
// GPS_Bots.c
// Equipe de soldados IA aliados que acompanha o jogador.
//
// Os bots sao entidades reais spawnadas por Resource.Load()+SpawnEntityPrefab(),
// sem prefab editado nem GUID. Este arquivo guarda apenas as referencias e as
// posicoes para os desenhos no mapa e no minimapa.
//------------------------------------------------------------------------------------------------

class GPS_Bots
{
    protected ref array<IEntity> m_aBots;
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
        foreach (IEntity bot : m_aBots)
        {
            if (bot)
                m_aPositions.Insert(bot.GetOrigin());
        }
    }

    //------------------------------------------------------------------------------------------------
    bool Spawn(IEntity player)
    {
        if (m_bSpawned)
            return true;
        if (!player)
            return false;

        m_aBots = new array<IEntity>();
        m_aPositions = new array<vector>();

        Resource charRes = Resource.Load(GPS_Config.BOT_PREFAB);
        if (!charRes || !charRes.IsValid())
            return false;

        Resource groupRes = Resource.Load(GPS_Config.BOT_GROUP_PREFAB);
        if (!groupRes || !groupRes.IsValid())
            return false;

        Faction faction = SCR_PlayerController.GetLocalControlledEntityFaction();

        vector origin = player.GetOrigin();
        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;

        SCR_AIGroup group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(groupRes, GetGame().GetWorld(), params));
        if (group)
        {
            if (faction)
                group.SetFaction(faction);
            group.SetImportance(SCR_EAISpawnImportance.CRITICAL);
        }

        for (int i = 0; i < GPS_Config.BOT_COUNT; i++)
        {
            float ang = (i * (360.0 / GPS_Config.BOT_COUNT)) * Math.DEG2RAD;
            float r = GPS_Config.BOT_SPAWN_RADIUS;
            vector pos = { origin[0] + Math.Cos(ang) * r, origin[1], origin[2] + Math.Sin(ang) * r };
            params.Transform[3] = pos;

            IEntity botEnt = GetGame().SpawnEntityPrefab(charRes, GetGame().GetWorld(), params);
            SCR_ChimeraCharacter bot = SCR_ChimeraCharacter.Cast(botEnt);
            if (!bot)
                continue;

            if (faction)
            {
                FactionAffiliationComponent facComp = FactionAffiliationComponent.Cast(bot.FindComponent(FactionAffiliationComponent));
                if (facComp)
                    facComp.SetAffiliatedFaction(faction);
            }

            AIControlComponent ctrl = AIControlComponent.Cast(bot.FindComponent(AIControlComponent));
            if (ctrl)
            {
                ctrl.ActivateAI();
                AIAgent agent = ctrl.GetAIAgent();
                if (group && agent)
                    group.AddAgent(agent);
            }

            m_aBots.Insert(bot);
        }

        if (group && m_aBots.Count() > 0)
            AddFollowWaypoint(group, player);

        m_bSpawned = true;
        Update();
        return m_aBots.Count() > 0;
    }

    //------------------------------------------------------------------------------------------------
    protected void AddFollowWaypoint(SCR_AIGroup group, IEntity player)
    {
        Resource wpRes = Resource.Load("Prefabs/AI/Waypoints/AIWaypoint_Follow.et");
        if (!wpRes || !wpRes.IsValid())
            return;

        EntitySpawnParams wpParams = new EntitySpawnParams();
        wpParams.TransformMode = ETransformMode.WORLD;
        wpParams.Transform[3] = player.GetOrigin();

        AIWaypoint wp = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(wpRes, GetGame().GetWorld(), wpParams));
        if (!wp)
            return;

        SCR_EntityWaypoint entityWp = SCR_EntityWaypoint.Cast(wp);
        if (entityWp)
            entityWp.SetEntity(player);

        group.AddWaypoint(wp);
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        // Na API publica nao ha delete de entidade runtime; apenas soltamos as
        // referencias. Os bots continuam no mundo ate o fim da missao.
        m_aBots = null;
        m_aPositions = null;
        m_bSpawned = false;
    }
}
