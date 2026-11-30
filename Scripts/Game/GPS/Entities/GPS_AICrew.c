//------------------------------------------------------------------------------------------------
// GPS_AICrew.c
// Tripulacao IA para os veiculos spawnados pelo jogador.
//
// O soldado e spawnado por prefab, tem IA ativada, entra num grupo proprio e
// e colocado DIRETAMENTE no compartimento de piloto/motorista com
// CompartmentAccessComponent.GetInVehicle() - o mesmo caminho usado pelo
// vanilla em BaseCompartmentSlot. Depois recebe um waypoint de movimento.
//
// Nao usamos mais mensagem "get in" com reserva manual de compartimento: a
// reacao da IA ignora compartimentos ja reservados (SCR_AIGoalReaction.c),
// o que deixava o piloto parado ao lado do veiculo.
//------------------------------------------------------------------------------------------------

class GPS_AICrew
{
    //------------------------------------------------------------------------------------------------
    // Coloca um soldado IA no compartimento de piloto/motorista do veiculo.
    // role: Pilot (helicoptero/tanque) ou Turret (atirador de torre).
    static AIAgent PutInVehicle(IEntity vehicle, ResourceName prefab, EAICompartmentType role, out SCR_AIGroup outGroup)
    {
        outGroup = null;
        if (!vehicle)
            return null;

        Resource charRes = Resource.Load(prefab);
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

        Faction faction = SCR_PlayerController.GetLocalControlledEntityFaction();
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
        AIAgent agent = ctrl.GetAIAgent();
        if (!agent)
            return null;

        // Grupo proprio: a tripulacao nao segue a equipe de bots do jogador.
        SCR_AIGroup group = CreateGroup(pos, faction);
        if (group)
        {
            group.AddAgent(agent);
            outGroup = group;
        }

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
            CompartmentAccessComponent access = CompartmentAccessComponent.Cast(
                ch.FindComponent(CompartmentAccessComponent));
            ChimeraWorld world = GetGame().GetWorld();
            bool paused = world && world.IsGameTimePaused();

            if (access)
                boarded = access.GetInVehicle(vehicle, slot, true, -1, ECloseDoorAfterActions.INVALID, paused);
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
    static AIAgent PutInVehicle(IEntity vehicle, ResourceName prefab, EAICompartmentType role)
    {
        SCR_AIGroup ignored;
        return PutInVehicle(vehicle, prefab, role, ignored);
    }

    //------------------------------------------------------------------------------------------------
    protected static SCR_AIGroup CreateGroup(vector pos, Faction faction)
    {
        Resource groupRes = Resource.Load(GPS_Config.BOT_GROUP_PREFAB);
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
    // Faz o grupo ir ate um ponto afastado — usado para o piloto de
    // helicoptero decolar em vez de ficar parado.
    static void DriveTo(SCR_AIGroup group, vector from, float distance)
    {
        if (!group)
            return;

        Resource wpRes = Resource.Load("Prefabs/AI/Waypoints/AIWaypoint_Move.et");
        if (!wpRes || !wpRes.IsValid())
            return;

        float ang = Math.RandomFloat(0, 360) * Math.DEG2RAD;
        float x = from[0] + Math.Cos(ang) * distance;
        float z = from[2] + Math.Sin(ang) * distance;
        float y = from[1];
        BaseWorld world = GetGame().GetWorld();
        if (world)
            y = world.GetSurfaceY(x, z) + 80.0; // altitude de voo para helicopteros

        EntitySpawnParams params = new EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        vector target = { x, y, z };
        params.Transform[3] = target;

        AIWaypoint wp = AIWaypoint.Cast(GetGame().SpawnEntityPrefab(wpRes, GetGame().GetWorld(), params));
        if (!wp)
            return;

        wp.SetCompletionRadius(50.0);
        group.AddWaypoint(wp);
    }
}
