//------------------------------------------------------------------------------------------------
// GPS_AICrew.c
// Tripulacao IA e helpers de IA usados pelo mod.
//
// IMPORTANTE: o Arma Reforger e server-authoritative. Soldados e veiculos
// spawnados no cliente existem apenas no cliente e NAO sao simulados pela IA
// (ficam parados, sem reacao). Por isso todo spawn/ordem daqui roda no SERVIDOR
// (via RPC do GPS_PlayerController) e as entidades sao replicadas aos clientes.
//
// O soldado e spawnado por prefab, tem IA ativada, entra num grupo proprio e
// e colocado DIRETAMENTE no compartimento de piloto/motorista com
// CompartmentAccessComponent.GetInVehicle() - o mesmo caminho usado pelo
// vanilla em BaseCompartmentSlot.
//------------------------------------------------------------------------------------------------

class GPS_AICrew
{
    //------------------------------------------------------------------------------------------------
    // Resolve uma entidade replicada a partir do RplId recebido por RPC.
    static IEntity ResolveEntity(RplId id)
    {
        if (!id || !id.IsValid())
            return null;

        RplComponent rpl = RplComponent.Cast(Replication.FindItem(id));
        if (!rpl)
            return null;

        return rpl.GetEntity();
    }

    //------------------------------------------------------------------------------------------------
    // Coloca um soldado IA no compartimento de piloto/motorista do veiculo.
    // role: Pilot (helicoptero/blindado) ou Turret (atirador de torre).
    // Deve ser chamado no SERVIDOR.
    static AIAgent PutInVehicle(IEntity vehicle, ResourceName prefab, EAICompartmentType role, Faction faction, out SCR_AIGroup outGroup)
    {
        outGroup = null;
        if (!vehicle)
            return null;

        // Resolve o prefab completo (com GUID) pelo catalogo de personagens da
        // faccao; evita o aviso "Wrong GUID/name" do Resource.Load sem GUID.
        prefab = GPS_PrefabResolver.ResolvePrefab(EEntityCatalogType.CHARACTER, SCR_Faction.Cast(faction), prefab);

        Resource charRes = GPS_Resources.Get(prefab);
        if (!charRes || !charRes.IsValid())
            return null;

        vector pos = vehicle.GetOrigin();
        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = pos;

        IEntity character = GetGame().SpawnEntityPrefab(charRes, GetGame().GetWorld(), params);
        SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(character);
        if (!ch)
            return null;

        if (faction)
        {
            FactionAffiliationComponent fac = FactionAffiliationComponent.Cast(ch.FindComponent(FactionAffiliationComponent));
            if (fac)
                fac.SetAffiliatedFaction(faction);
        }

        AIControlComponent ctrl = AIControlComponent.Cast(ch.FindComponent(AIControlComponent));
        if (!ctrl)
            return null;

        ctrl.ActivateAI();
        AIAgent agent = ctrl.GetControlAIAgent();
        if (!agent)
            return null;

        // Compartimento desejado.
        ECompartmentType wanted = ECompartmentType.PILOT;
        if (role == EAICompartmentType.Turret)
            wanted = ECompartmentType.TURRET;
        else if (role == EAICompartmentType.Cargo)
            wanted = ECompartmentType.CARGO;

        BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(
            vehicle.FindComponent(BaseCompartmentManagerComponent));
        BaseCompartmentSlot slot = null;
        if (mgr)
        {
            array<BaseCompartmentSlot> compartments = {};
            mgr.GetCompartments(compartments);
            foreach (BaseCompartmentSlot comp : compartments)
            {
                if (comp.IsReserved() || comp.GetOccupant())
                    continue;
                if (SCR_AICompartmentHandling.CompartmentClassToType(comp.Type()) != wanted)
                    continue;

                slot = comp;
                break;
            }
        }

        // Embarque direto (forceTeleport = true), sem reserva previa.
        bool boarded = false;
        if (slot)
        {
            CompartmentAccessComponent access = ch.GetCompartmentAccessComponent();
            ChimeraWorld world = GetGame().GetWorld();
            bool paused = world && world.IsGameTimePaused();

            if (access)
                boarded = access.GetInVehicle(vehicle, slot, true, -1, ECloseDoorAfterActions.INVALID, paused);

            // GetInVehicle com teleport forçado nem sempre dispara o callback de
            // compartimento antes do grupo ser criado: sem o estado IN_VEHICLE a
            // IA ocupa o assento mas nao recebe a tarefa de dirigir. Registramos
            // APENAS os estados de unidade — sem chamar OnVehicleEntered(), que
            // dispararia o ScriptInvoker de compartimento; quando o callback real
            // do motor chegasse, o evento rodaria duas vezes (ordem duplicada).
            // O OnAgentAdded (logo abaixo, ao criar o grupo) ve o estado
            // IN_VEHICLE e registra o veiculo/subgrupo do motorista.
            if (boarded)
            {
                AIAgent ag = ctrl.GetControlAIAgent();
                SCR_ChimeraAIAgent chimera = SCR_ChimeraAIAgent.Cast(ag);
                if (chimera && chimera.m_InfoComponent && !chimera.m_InfoComponent.HasUnitState(EUnitState.IN_VEHICLE))
                {
                    chimera.m_InfoComponent.AddUnitState(EUnitState.IN_VEHICLE);
                    if (slot.GetType() == ECompartmentType.PILOT)
                        chimera.m_InfoComponent.AddUnitState(EUnitState.PILOT);
                }
            }
        }

        // O grupo e criado DEPOIS do embarque de proposito: ao adicionar o
        // agente, o SCR_AIGroupUtilityComponent detecta o estado IN_VEHICLE e
        // registra o veiculo no grupo (subgrupo/fireteam). Sem esse registro a
        // IA ocupa o assento mas nao recebe a tarefa de dirigir.
        SCR_AIGroup group = CreateGroup(pos, faction);
        if (group)
        {
            group.ActivateAI();
            group.AddAgent(agent);
            outGroup = group;
        }

        // Fallback: avisa a IA para entrar (a reacao reserva o assento sozinha).
        if (!boarded)
        {
            AICommunicationComponent comms = agent.GetCommunicationComponent();
            if (comms)
                SCR_AIMessageHandling.SendGetInMessage(agent, vehicle, role, null, comms);
        }

        return agent;
    }

    //------------------------------------------------------------------------------------------------
    // True se o jogador estiver no compartimento de PILOTO/MOTORISTA do veiculo.
    // Entrar como passageiro/atirador NAO conta: nesse caso a IA continua
    // dirigindo normalmente.
    static bool IsPlayerDriving(IEntity vehicle, IEntity player)
    {
        if (!vehicle || !player)
            return false;

        ChimeraCharacter character = ChimeraCharacter.Cast(player);
        if (!character)
            return false;

        CompartmentAccessComponent access = CompartmentAccessComponent.Cast(
            character.GetCompartmentAccessComponent());
        if (!access || access.GetVehicleIn(character) != vehicle)
            return false;

        BaseCompartmentSlot slot = access.GetCompartment();
        if (!slot)
            return false;

        return slot.GetType() == ECompartmentType.PILOT;
    }

    //------------------------------------------------------------------------------------------------
    // True se algum assento de PILOTO/MOTORISTA tem ocupante que nao e o
    // jogador (ou seja, a IA esta no comando do veiculo). Le os ocupantes
    // replicados, entao funciona no cliente.
    static bool IsCrewOccupying(IEntity vehicle, IEntity player)
    {
        if (!vehicle)
            return false;

        BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(
            vehicle.FindComponent(BaseCompartmentManagerComponent));
        if (!mgr)
            return false;

        array<BaseCompartmentSlot> compartments = {};
        mgr.GetCompartments(compartments);
        foreach (BaseCompartmentSlot comp : compartments)
        {
            if (!comp)
                continue;
            if (SCR_AICompartmentHandling.CompartmentClassToType(comp.Type()) != EAICompartmentType.Pilot)
                continue;

            IEntity occupant = comp.GetOccupant();
            if (occupant && occupant != player)
                return true;
        }

        return false;
    }

    //------------------------------------------------------------------------------------------------
    // Chamado no SERVIDOR quando o jogador assume o assento de piloto/motorista.
    // O motor ejeta o soldado IA, mas nem sempre dispara os callbacks de
    // compartimento: o agente fica no subgrupo do veiculo sem tarefa (parado
    // fora) e o waypoint antigo continua ativo. Aqui limpamos as ordens e
    // reconstruimos o estado do agente para ele voltar a se comportar como
    // infantaria normal, seguindo o jogador a pe.
    static void ReleaseVehicleControl(SCR_AIGroup group, IEntity player)
    {
        if (!group)
            return;

        ClearWaypoints(group);

        array<AIAgent> agents = {};
        group.GetAgents(agents);

        foreach (AIAgent agent : agents)
        {
            if (!agent)
                continue;

            IEntity ent = agent.GetControlledEntity();
            if (!ent || ent == player)
                continue;

            SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
            if (!ch)
                continue;
            SCR_CharacterControllerComponent chCtrl = SCR_CharacterControllerComponent.Cast(ch.GetCharacterController());
            if (chCtrl && chCtrl.GetLifeState() == ECharacterLifeState.DEAD)
                continue;

            // Estado IN_VEHICLE/PILOT obsoleto faria OnAgentAdded registrar o
            // veiculo de novo e recriar o subgrupo do motorista.
            SCR_ChimeraAIAgent chimera = SCR_ChimeraAIAgent.Cast(agent);
            SCR_AIInfoComponent info = null;
            if (chimera)
                info = chimera.m_InfoComponent;
            if (info)
            {
                info.RemoveUnitState(EUnitState.IN_VEHICLE);
                info.RemoveUnitState(EUnitState.PILOT);
                info.RemoveUnitState(EUnitState.IN_TURRET);
            }

            // Remove/readd: OnAgentRemoved desfaz o fireteam e o subgrupo do
            // veiculo, OnAgentAdded devolve o agente ao handler padrao.
            group.RemoveAgent(agent);
            group.AddAgent(agent);
            agent.ActivateAI();
        }

        if (player)
            AddFollowWaypoint(group, player);

        Print("GPS CREW: jogador assumiu a direcao; tripulacao IA liberada do veiculo.");
    }

    //------------------------------------------------------------------------------------------------
    // Cria um grupo de IA no servidor. O grupo e replicado aos clientes.
    static SCR_AIGroup CreateGroup(vector pos, Faction faction)
    {
        // O prefab de grupo usado pelo comando vanilla e replicado. O
        // Group_Base.et simples nao tem RplComponent, entao seu RplId fica
        // invalido e o cliente nao consegue mandar ordens para o grupo.
        ResourceName prefabName = GPS_Config.BOT_GROUP_PREFAB;
        SCR_CommandingManagerComponent commanding = SCR_CommandingManagerComponent.GetInstance();
        if (commanding)
        {
            ResourceName commandPrefab = commanding.GetGroupPrefab();
            if (commandPrefab != "")
                prefabName = commandPrefab;
        }

        Resource groupRes = GPS_Resources.Get(prefabName);
        if (!groupRes || !groupRes.IsValid())
            return null;

        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = pos;

        SCR_AIGroup group = SCR_AIGroup.Cast(GetGame().SpawnEntityPrefab(groupRes, GetGame().GetWorld(), params));
        if (!group)
            return null;

        if (faction)
            group.SetFaction(faction);
        group.SetImportance(SCR_EAISpawnImportance.CRITICAL);
        return group;
    }

    //------------------------------------------------------------------------------------------------
    // Remove todas as ordens pendentes do grupo. Usado antes de emitir uma
    // nova ordem (seguir o jogador, embarcar, mover).
    static void ClearWaypoints(SCR_AIGroup group)
    {
        if (!group)
            return;

        array<AIWaypoint> waypoints = {};
        group.GetWaypoints(waypoints);
        foreach (AIWaypoint wp : waypoints)
        {
            if (wp)
                group.RemoveWaypoint(wp);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Waypoint "Follow" do vanilla: faz o grupo seguir uma entidade.
    // Spawn LOCAL (o vanilla usa SpawnEntityPrefabLocal para waypoints); o
    // waypoint precisa existir no mundo onde a IA e simulada (servidor).
    static bool AddFollowWaypoint(SCR_AIGroup group, IEntity target)
    {
        if (!group || !target)
            return false;

        Resource wpRes = GPS_Resources.Get("Prefabs/AI/Waypoints/AIWaypoint_Follow.et");
        if (!wpRes || !wpRes.IsValid())
            return false;

        ClearWaypoints(group);

        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = target.GetOrigin();

        SCR_EntityWaypoint wp = SCR_EntityWaypoint.Cast(
            GetGame().SpawnEntityPrefabLocal(wpRes, GetGame().GetWorld(), params));
        if (!wp)
            return false;

        wp.SetEntity(target);
        wp.SetPriorityLevel(SCR_AIActionBase.PRIORITY_LEVEL_PLAYER);
        group.AddWaypoint(wp);
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Deixa o grupo em prontidao de combate (abrir fogo a vontade). Chamado
    // quando os soldados embarcam para nao ficarem passivos dentro do veiculo.
    static void SetCombatReady(SCR_AIGroup group)
    {
        if (!group)
            return;

        SCR_AIGroupUtilityComponent utility = group.GetGroupUtilityComponent();
        if (utility)
            utility.SetCombatMode(EAIGroupCombatMode.FIRE_AT_WILL);
    }

    //------------------------------------------------------------------------------------------------
    // Cria o waypoint de embarque para o veiculo (uma vez: se ja existe um para
    // o mesmo veiculo, nao recria — recriar cancelaria o soldado que ja esta
    // no meio do caminho). `created` diz se o waypoint foi criado agora.
    // Retorna false apenas se o prefab do waypoint nao carregar.
    protected static bool EnsureBoardingWaypoint(SCR_AIGroup group, IEntity vehicle, out bool created)
    {
        created = false;

        array<AIWaypoint> waypoints = {};
        group.GetWaypoints(waypoints);
        foreach (AIWaypoint existing : waypoints)
        {
            SCR_BoardingEntityWaypoint boarding = SCR_BoardingEntityWaypoint.Cast(existing);
            if (boarding && boarding.GetEntity() == vehicle)
                return true;
        }

        Resource wpRes = GPS_Resources.Get(GPS_Config.BOT_BOARD_WAYPOINT_PREFAB);
        if (!wpRes || !wpRes.IsValid())
            return false;

        ClearWaypoints(group);

        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = vehicle.GetOrigin();

        SCR_BoardingEntityWaypoint wp = SCR_BoardingEntityWaypoint.Cast(
            GetGame().SpawnEntityPrefabLocal(wpRes, GetGame().GetWorld(), params));
        if (!wp)
            return false;

        wp.SetEntity(vehicle);
        wp.SetCompletionRadius(6.0);
        wp.SetPriorityLevel(SCR_AIActionBase.PRIORITY_LEVEL_PLAYER);
        group.AddWaypoint(wp);
        created = true;
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Waypoint "GetIn" do vanilla (SCR_BoardingEntityWaypoint): faz o grupo
    // embarcar no veiculo informado.
    //
    // Pode ser chamado varias vezes: se o waypoint de embarque para o mesmo
    // veiculo ja existe, ele NAO e recriado (recriar cancelaria o soldado que
    // ja esta no meio do caminho). Em toda chamada as mensagens individuais
    // sao reenviadas; a prontidao de combate e aplicada na primeira ordem.
    static bool OrderBoard(SCR_AIGroup group, IEntity vehicle)
    {
        if (!group || !vehicle)
            return false;

        bool created;
        if (!EnsureBoardingWaypoint(group, vehicle, created))
            return false;

        // Prontidao de combate so na primeira ordem de embarque; nos
        // reforcos o modo escolhido pelo jogador nao e sobrescrito.
        if (created)
            SetCombatReady(group);

        SendBoardMessages(group, vehicle);
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Reembarque do motorista/piloto IA depois que o jogador devolve o veiculo
    // (o motor ejeta quem esta no assento, e o agente fica a pe). Mesma
    // mecanica do embarque, mas a mensagem individual pede o assento de
    // PILOTO/MOTORISTA, nao as torres: o objetivo e ele voltar a dirigir.
    static bool OrderDriverBoard(SCR_AIGroup group, IEntity vehicle)
    {
        if (!group || !vehicle)
            return false;

        bool created;
        if (!EnsureBoardingWaypoint(group, vehicle, created))
            return false;

        SendDriverBoardMessages(group, vehicle);
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Mensagens de reembarque do motorista: cada agente fora do veiculo recebe
    // ordem GetIn para o assento de PILOTO/MOTORISTA (o embarque comum
    // preenche as torres primeiro; aqui o objetivo e devolver quem dirige).
    protected static void SendDriverBoardMessages(SCR_AIGroup group, IEntity vehicle)
    {
        array<AIAgent> agents = {};
        group.GetAgents(agents);

        foreach (AIAgent agent : agents)
        {
            if (!agent)
                continue;

            IEntity ent = agent.GetControlledEntity();
            if (!ent)
                continue;

            ChimeraCharacter character = ChimeraCharacter.Cast(ent);
            if (!character)
                continue;

            SCR_CharacterControllerComponent chCtrl = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());
            if (chCtrl && chCtrl.GetLifeState() == ECharacterLifeState.DEAD)
                continue;

            CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
            if (access && access.GetVehicleIn(character) == vehicle)
                continue;

            // Quem ja esta a caminho do veiculo nao recebe a ordem de novo.
            SCR_ChimeraAIAgent chimera = SCR_ChimeraAIAgent.Cast(agent);
            if (chimera && chimera.m_UtilityComponent && chimera.m_UtilityComponent.FindActionOfType(SCR_AIGetInVehicle))
                continue;

            AICommunicationComponent comms = agent.GetCommunicationComponent();
            if (comms)
                SCR_AIMessageHandling.SendGetInMessage(agent, vehicle, EAICompartmentType.Pilot, null, comms);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Envia a ordem de embarcar para cada soldado a pe. As torres sao
    // preenchidas primeiro (atiradores de porta usam as armas do veiculo) e
    // o restante vai para a carga.
    protected static void SendBoardMessages(SCR_AIGroup group, IEntity vehicle)
    {
        array<AIAgent> agents = {};
        group.GetAgents(agents);

        int freeTurrets = CountFreeCompartments(vehicle, EAICompartmentType.Turret);

        foreach (AIAgent agent : agents)
        {
            if (!agent)
                continue;

            IEntity ent = agent.GetControlledEntity();
            if (!ent)
                continue;

            ChimeraCharacter character = ChimeraCharacter.Cast(ent);
            if (!character)
                continue;

            SCR_CharacterControllerComponent chCtrl = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());
            if (chCtrl && chCtrl.GetLifeState() == ECharacterLifeState.DEAD)
                continue;

            CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
            if (access && access.GetVehicleIn(character) == vehicle)
                continue;

            // Quem ja esta indo para o veiculo nao recebe a ordem de novo: o
            // reforco existe para recuperar ordens perdidas, nao para reiniciar
            // o caminho de quem ja esta no meio dele.
            SCR_ChimeraAIAgent chimera = SCR_ChimeraAIAgent.Cast(agent);
            if (chimera && chimera.m_UtilityComponent && chimera.m_UtilityComponent.FindActionOfType(SCR_AIGetInVehicle))
                continue;

            EAICompartmentType compartmentType = EAICompartmentType.Cargo;
            if (freeTurrets > 0)
            {
                compartmentType = EAICompartmentType.Turret;
                freeTurrets--;
            }

            AICommunicationComponent comms = agent.GetCommunicationComponent();
            if (comms)
                SCR_AIMessageHandling.SendGetInMessage(agent, vehicle, compartmentType, null, comms);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Conta compartimentos livres do tipo pedido (Pilot/Turret/Cargo).
    static int CountFreeCompartments(IEntity vehicle, EAICompartmentType wanted)
    {
        if (!vehicle)
            return 0;

        BaseCompartmentManagerComponent mgr = BaseCompartmentManagerComponent.Cast(
            vehicle.FindComponent(BaseCompartmentManagerComponent));
        if (!mgr)
            return 0;

        array<BaseCompartmentSlot> compartments = {};
        mgr.GetCompartments(compartments);

        int count = 0;
        foreach (BaseCompartmentSlot comp : compartments)
        {
            if (!comp || comp.IsReserved() || comp.GetOccupant())
                continue;
            if (SCR_AICompartmentHandling.CompartmentClassToType(comp.Type()) != wanted)
                continue;
            count++;
        }

        return count;
    }

    //------------------------------------------------------------------------------------------------
    // Ordena o grupo a se mover ate um ponto, substituindo as ordens anteriores.
    static bool MoveGroupTo(SCR_AIGroup group, vector target, float completionRadius)
    {
        if (!group)
            return false;

        Resource wpRes = GPS_Resources.Get("Prefabs/AI/Waypoints/AIWaypoint_Move.et");
        if (!wpRes || !wpRes.IsValid())
            return false;

        ClearWaypoints(group);

        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = target;

        AIWaypoint wp = AIWaypoint.Cast(
            GetGame().SpawnEntityPrefabLocal(wpRes, GetGame().GetWorld(), params));
        if (!wp)
            return false;

        wp.SetCompletionRadius(completionRadius);
        group.AddWaypoint(wp);
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Faz o grupo ir ate um ponto afastado — usado para o piloto de
    // helicoptero decolar em vez de ficar parado.
    static void DriveTo(SCR_AIGroup group, vector from, float distance)
    {
        if (!group)
            return;

        float ang = Math.RandomFloat(0, 360) * Math.DEG2RAD;
        float x = from[0] + Math.Cos(ang) * distance;
        float z = from[2] + Math.Sin(ang) * distance;
        float y = from[1];
        BaseWorld world = GetGame().GetWorld();
        if (world)
            y = world.GetSurfaceY(x, z) + 150.0; // altitude de voo para helicopteros

        vector target = { x, y, z };
        MoveGroupTo(group, target, 50.0);
    }
}
