//------------------------------------------------------------------------------------------------
// GPS_Bots.c
// Equipe de soldados IA aliados que acompanha o jogador.
//
// IMPORTANTE: o spawn e as ordens rodam no SERVIDOR (RPC do GPS_PlayerController).
// Soldados spawnados no cliente nao sao simulados pela IA e ficam parados.
// O cliente guarda apenas os RplIds recebidos de volta para desenhar os pontos
// verdes no mapa/minimapa e para pedir ordens (embarcar/seguir).
//
// Os bots entram no GRUPO DO JOGADOR (grupo "slave" da faccao) quando existe,
// para o menu de comandos do vanilla controla-los. Sem grupo, o mod cria um
// grupo proprio e usa waypoint de seguir.
//------------------------------------------------------------------------------------------------

class GPS_Bots
{
    protected ref array<RplId> m_aBotIds;
    protected ref array<IEntity> m_aBots;
    protected ref array<vector> m_aPositions;
    protected RplId m_GroupId;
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
    RplId GetGroupId()
    {
        if (!m_GroupId)
            return RplId.Invalid();
        return m_GroupId;
    }

    //------------------------------------------------------------------------------------------------
    void Update(IEntity player)
    {
        Resolve();

        if (!m_aPositions)
            m_aPositions = new array<vector>();
        m_aPositions.Clear();

        foreach (IEntity bot : m_aBots)
        {
            if (bot)
                m_aPositions.Insert(bot.GetOrigin());
        }
    }

    //------------------------------------------------------------------------------------------------
    // Reresolve os RplIds: a replicacao pode chegar alguns ticks depois do RPC.
    protected void Resolve()
    {
        if (!m_aBots)
            m_aBots = new array<IEntity>();

        m_aBots.Clear();
        if (!m_aBotIds)
            return;

        foreach (RplId id : m_aBotIds)
            m_aBots.Insert(GPS_AICrew.ResolveEntity(id));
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
        m_aBotIds = new array<RplId>();
        m_aBots = new array<IEntity>();
        m_aPositions = new array<vector>();
        m_GroupId = RplId.Invalid();

        if (m_Controller)
            m_Controller.RequestBotsSpawn();

        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Chamado no cliente quando o servidor responde com os IDs replicados.
    void ApplySpawn(array<RplId> botIds, RplId groupId)
    {
        m_aBotIds = botIds;
        m_GroupId = groupId;
        m_bSpawned = m_aBotIds && m_aBotIds.Count() > 0;
        Resolve();
        Update(null);
    }

    //------------------------------------------------------------------------------------------------
    bool AllBotsInside(IEntity vehicle)
    {
        if (!vehicle || !m_aBots || m_aBots.Count() == 0)
            return false;

        int alive = 0;
        int unknown = 0;
        foreach (IEntity bot : m_aBots)
        {
            if (!bot)
            {
                unknown++;
                continue;
            }

            ChimeraCharacter character = ChimeraCharacter.Cast(bot);
            if (!character)
            {
                unknown++;
                continue;
            }

            // Soldado morto nao precisa embarcar (senao o helicoptero ficaria
            // esperando para sempre).
            SCR_CharacterControllerComponent chCtrl = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());
            if (chCtrl && chCtrl.GetLifeState() == ECharacterLifeState.DEAD)
                continue;

            alive++;

            CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
            if (!access || access.GetVehicleIn(character) != vehicle)
                return false;
        }

        if (alive > 0)
            return true;

        // Nenhum soldado vivo conhecido: espera apenas se ainda ha IDs que a
        // replicacao nao resolveu. Se todos morreram, nao bloqueia a decolagem.
        return unknown == 0;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: spawna os bots, coloca no grupo do jogador (ou grupo proprio) e
    // adiciona o waypoint de seguir. Preenche os RplIds devolvidos ao cliente.
    static void ServerSpawn(int playerId, out array<RplId> botIds, out RplId groupId)
    {
        botIds = {};
        groupId = RplId.Invalid();

        if (playerId < 1)
            return;

        IEntity player = GetGame().GetPlayerManager().GetPlayerControlledEntity(playerId);
        if (!player)
            return;

        Faction faction = GetPlayerFaction(player);

        // Resolve o prefab completo (com GUID) pelo catalogo de personagens da
        // faccao; evita o aviso "Wrong GUID/name" do Resource.Load sem GUID.
        ResourceName botPrefab = GPS_PrefabResolver.ResolvePrefab(
            EEntityCatalogType.CHARACTER, SCR_Faction.Cast(faction), GPS_Config.BOT_PREFAB);

        Resource charRes = GPS_Resources.Get(botPrefab);
        if (!charRes || !charRes.IsValid())
            return;

        vector origin = player.GetOrigin();
        BaseWorld world = GetGame().GetWorld();

        // Prioridade: grupo slave do jogador (comandavel). Sem ele, grupo proprio.
        SCR_AIGroup playerGroup = null;
        SCR_AIGroup group = null;
        SCR_PlayerControllerGroupComponent groupController = null;
        SCR_GroupsManagerComponent groupsManager = SCR_GroupsManagerComponent.GetInstance();
        if (groupsManager)
            playerGroup = groupsManager.GetPlayerGroup(playerId);

        SCR_PlayerController pc = SCR_PlayerController.Cast(
            GetGame().GetPlayerManager().GetPlayerController(playerId));
        if (pc)
            groupController = SCR_PlayerControllerGroupComponent.Cast(
                pc.FindComponent(SCR_PlayerControllerGroupComponent));

        // Sem grupo de jogador na missao, criamos um grupo jogavel e colocamos
        // o jogador nele. Assim o menu de comandos vanilla controla os bots.
        if (!playerGroup && groupsManager && faction)
        {
            playerGroup = groupsManager.CreateNewPlayableGroup(faction);
            if (playerGroup)
            {
                playerGroup.AddPlayer(playerId);
                playerGroup.SetGroupLeader(playerId);
            }
        }

        if (playerGroup)
            group = playerGroup.GetSlave();

        // Ultimo recurso: grupo proprio de IA, ligado ao grupo do jogador como
        // subgrupo para continuar comandavel.
        if (!group)
        {
            group = GPS_AICrew.CreateGroup(origin, faction);
            if (group && playerGroup && groupsManager)
            {
                RplComponent masterRpl = RplComponent.Cast(playerGroup.FindComponent(RplComponent));
                RplComponent slaveRpl = RplComponent.Cast(group.FindComponent(RplComponent));
                if (masterRpl && slaveRpl)
                    groupsManager.RequestSetGroupSlave(masterRpl.Id(), slaveRpl.Id());
            }
        }
        if (!group)
            return;

        // Grupo ativo e em prontidao de combate desde o spawn (FIRE_AT_WILL).
        group.ActivateAI();
        GPS_AICrew.SetCombatReady(group);

        RplComponent groupRpl = RplComponent.Cast(group.FindComponent(RplComponent));
        if (groupRpl)
            groupId = groupRpl.Id();

        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;

        for (int i = 0; i < GPS_Config.BOT_COUNT; i++)
        {
            float ang = (i * (360.0 / GPS_Config.BOT_COUNT)) * Math.DEG2RAD;
            float r = GPS_Config.BOT_SPAWN_RADIUS;
            float x = origin[0] + Math.Cos(ang) * r;
            float z = origin[2] + Math.Sin(ang) * r;
            float y = origin[1];
            if (world)
                y = world.GetSurfaceY(x, z) + 0.2;

            vector spawnPos = { x, y, z };
            params.Transform[3] = spawnPos;

            IEntity botEnt = GetGame().SpawnEntityPrefab(charRes, world, params);
            SCR_ChimeraCharacter bot = SCR_ChimeraCharacter.Cast(botEnt);
            if (!bot)
                continue;

            if (faction)
            {
                FactionAffiliationComponent facComp = FactionAffiliationComponent.Cast(
                    bot.FindComponent(FactionAffiliationComponent));
                if (facComp)
                    facComp.SetAffiliatedFaction(faction);
            }

            AIControlComponent ctrl = AIControlComponent.Cast(bot.FindComponent(AIControlComponent));
            if (!ctrl)
                continue;

            ctrl.ActivateAI();

            if (groupController && playerGroup && playerGroup.GetSlave() == group)
                groupController.AddAIToSlaveGroup(bot, playerGroup);
            else
                group.AddAgentFromControlledEntity(bot);

            RplComponent botRpl = RplComponent.Cast(bot.FindComponent(RplComponent));
            if (botRpl)
                botIds.Insert(botRpl.Id());
        }

        // Waypoint de seguir o jogador (grupo slave do jogador ou grupo proprio).
        GPS_AICrew.AddFollowWaypoint(group, player);
    }

    //------------------------------------------------------------------------------------------------
    protected static Faction GetPlayerFaction(IEntity player)
    {
        SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(player);
        if (character)
            return character.GetFaction();

        return null;
    }

    //------------------------------------------------------------------------------------------------
    void Destroy()
    {
        m_aBotIds = null;
        m_aBots = null;
        m_aPositions = null;
        m_GroupId = RplId.Invalid();
        m_Controller = null;
        m_bSpawned = false;
    }
}
