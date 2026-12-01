//------------------------------------------------------------------------------------------------
// GPS_VehicleProtection.c
// Numpad5: combustível infinito e antidano infinito em carros e aeronaves.
//
// Tudo roda no SERVIDOR (master): BaseFuelNode.SetFuel() e
// DamageManagerComponent.EnableDamageHandling() só têm efeito no master. O
// cliente apenas pede o toggle por RPC e recebe o estado de volta para o HUD.
//
// Combustível: cada tanque (FuelManagerComponent/BaseFuelNode) volta para o
// máximo. O antidano usa o mesmo recurso da proteção de spawn do vanilla:
// EnableDamageHandling(false) deixa a viatura imune a tiros, explosões,
// colisão e fogo; ao desligar, o dano volta a ser processado normalmente.
//
// Nada roda por frame: o servidor usa um CallLater repetido a cada
// GPS_Config.VEHICLE_PROTECT_INTERVAL_MS (100 ms = 10 Hz), igual ao GPS.
//------------------------------------------------------------------------------------------------

class GPS_VehicleProtection
{
    // Jogadores que ligaram a proteção (por playerId).
    protected static ref array<int> s_aPlayers = new array<int>();

    // Helicópteros/blindados spawnados pelo mod (qualquer jogador).
    protected static ref array<IEntity> s_aVehicles = new array<IEntity>();

    // Viaturas protegidas no tick atual, para desfazer a proteção quando o
    // jogador desembarcar/desligar (o dano volta a valer).
    protected static ref array<IEntity> s_aProtected = new array<IEntity>();

    protected static bool s_bTicking;

    //------------------------------------------------------------------------------------------------
    static bool IsEnabled(int playerId)
    {
        return s_aPlayers.Find(playerId) != -1;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: liga/desliga para um jogador e garante que o loop está ativo.
    // Não há como cancelar um CallLater repetido; quando ninguém está com a
    // proteção ligada o tick apenas desfaz o que sobrou (custo zero).
    static bool ToggleForPlayer(int playerId)
    {
        if (!Replication.IsServer() || playerId < 1)
            return false;

        int index = s_aPlayers.Find(playerId);
        bool enabled;
        if (index != -1)
        {
            s_aPlayers.Remove(index);
            enabled = false;
        }
        else
        {
            s_aPlayers.Insert(playerId);
            enabled = true;
        }

        if (!s_bTicking)
        {
            s_bTicking = true;
            GetGame().GetCallqueue().CallLater(Tick, GPS_Config.VEHICLE_PROTECT_INTERVAL_MS, true);
        }

        // Aplica (ou desfaz) na hora, sem esperar o próximo tick.
        Tick();

        Print(string.Format("GPS VEICULO: jogador %1 combustivel/antidano infinito %2", playerId, enabled));
        return enabled;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: registra viaturas spawnadas pelo mod. Chamado no spawn, mesmo
    // que a proteção ainda esteja desligada (para valer se ligar depois).
    static void TrackVehicle(IEntity vehicle)
    {
        if (!Replication.IsServer() || !vehicle)
            return;
        if (s_aVehicles.Find(vehicle) != -1)
            return;
        s_aVehicles.Insert(vehicle);
    }

    //------------------------------------------------------------------------------------------------
    protected static void Tick()
    {
        if (!Replication.IsServer())
            return;

        // Viaturas que devem ficar protegidas agora.
        array<IEntity> current = new array<IEntity>();

        if (s_aPlayers.Count() > 0)
        {
            PlayerManager pm = GetGame().GetPlayerManager();
            if (pm)
            {
                foreach (int playerId : s_aPlayers)
                {
                    IEntity player = pm.GetPlayerControlledEntity(playerId);
                    if (!player)
                        continue;

                    // Qualquer viatura em que o jogador esteja: carro, blindado,
                    // helicóptero ou barco.
                    IEntity vehicle = GetVehicle(player);
                    if (vehicle)
                        AddUnique(current, vehicle);
                }
            }

            foreach (IEntity tracked : s_aVehicles)
            {
                // Viatura apagada da cena não deve ser tocada de novo.
                if (!tracked || tracked.IsDeleted())
                    continue;
                AddUnique(current, tracked);
            }
        }

        // Desfaz a proteção de quem saiu da lista (desembarcou ou desligou).
        foreach (IEntity vehicle : s_aProtected)
        {
            if (!vehicle || vehicle.IsDeleted())
                continue;
            if (current.Find(vehicle) != -1)
                continue;

            SetProtected(vehicle, false);
        }

        foreach (IEntity vehicle : current)
            SetProtected(vehicle, true);

        s_aProtected = current;
    }

    //------------------------------------------------------------------------------------------------
    protected static void AddUnique(array<IEntity> list, IEntity entity)
    {
        if (!entity)
            return;
        if (list.Find(entity) != -1)
            return;
        list.Insert(entity);
    }

    //------------------------------------------------------------------------------------------------
    protected static IEntity GetVehicle(IEntity player)
    {
        ChimeraCharacter character = ChimeraCharacter.Cast(player);
        if (!character)
            return null;

        CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
        if (!access)
            return null;

        return access.GetVehicleIn(character);
    }

    //------------------------------------------------------------------------------------------------
    protected static void SetProtected(IEntity vehicle, bool protect)
    {
        if (!vehicle)
            return;

        SetDamageProtected(vehicle, protect);

        if (protect)
            RefillFuelHierarchy(vehicle);
    }

    //------------------------------------------------------------------------------------------------
    // O dano é desligado na viatura e nas peças com damage manager próprio
    // (rotores, torres). Personagens nunca são afetados.
    protected static void SetDamageProtected(IEntity entity, bool protect)
    {
        if (!entity || entity.IsDeleted())
            return;

        DamageManagerComponent dmg = DamageManagerComponent.Cast(entity.FindComponent(DamageManagerComponent));
        if (dmg && !SCR_CharacterDamageManagerComponent.Cast(dmg))
        {
            if (protect)
            {
                if (dmg.IsDamageHandlingEnabled())
                    dmg.EnableDamageHandling(false);
            }
            else if (!dmg.IsDamageHandlingEnabled())
            {
                dmg.EnableDamageHandling(true);
            }
        }

        IEntity child = entity.GetChildren();
        while (child)
        {
            SetDamageProtected(child, protect);
            child = child.GetSibling();
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillFuelHierarchy(IEntity entity)
    {
        if (!entity || entity.IsDeleted())
            return;

        RefillFuelOnEntity(entity);

        IEntity child = entity.GetChildren();
        while (child)
        {
            RefillFuelHierarchy(child);
            child = child.GetSibling();
        }
    }

    //------------------------------------------------------------------------------------------------
    // Enche todos os tanques da entidade. Só mexe no que realmente baixou, para
    // não replicar o mesmo valor a cada tick.
    protected static void RefillFuelOnEntity(IEntity entity)
    {
        FuelManagerComponent fuel = FuelManagerComponent.Cast(entity.FindComponent(FuelManagerComponent));
        if (!fuel)
            return;

        array<BaseFuelNode> nodes = new array<BaseFuelNode>();
        if (fuel.GetFuelNodesList(nodes) <= 0)
            return;

        foreach (BaseFuelNode node : nodes)
        {
            if (!node)
                continue;

            float max = node.GetMaxFuel();
            if (max <= 0)
                continue;

            if (node.GetFuel() < max - GPS_Config.VEHICLE_FUEL_EPSILON)
                node.SetFuel(max);
        }
    }
}
