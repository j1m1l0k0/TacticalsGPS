//------------------------------------------------------------------------------------------------
// GPS_InfiniteAmmo.c
// Munição infinita ligada por Numpad7: jogador, helicópteros e blindados.
//
// A recarga roda no SERVIDOR (master), porque BaseMagazineComponent.SetAmmoCount()
// e RocketEjectorMuzzleComponent.ReloadBarrel() só têm efeito no master. O cliente
// apenas pede o toggle por RPC e recebe de volta o estado para o HUD.
//
// A varredura cobre o jogador, a viatura em que ele está e os helicópteros/
// blindados spawnados pelo mod. Dentro de cada viatura são visitados os filhos,
// os itens presos em slots (rack de armas/pilones) e os paiós das torres.
//
// Nada é feito por frame: o servidor usa um CallLater repetido a cada
// GPS_Config.AMMO_REFILL_INTERVAL_MS (100 ms = 10 Hz), o mesmo intervalo do GPS.
//------------------------------------------------------------------------------------------------

class GPS_InfiniteAmmo
{
    // Jogadores que ligaram a munição infinita (por playerId).
    protected static ref array<int> s_aPlayers = new array<int>();

    // Helicópteros/blindados spawnados pelo mod (qualquer jogador).
    protected static ref array<IEntity> s_aVehicles = new array<IEntity>();

    protected static bool s_bTicking;

    //------------------------------------------------------------------------------------------------
    static bool IsEnabled(int playerId)
    {
        return s_aPlayers.Find(playerId) != -1;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: liga/desliga para um jogador e garante que o loop está ativo.
    // Não há como cancelar um CallLater repetido; quando ninguém está com a
    // munição infinita ligada o tick apenas sai no primeiro if (custo zero).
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
            GetGame().GetCallqueue().CallLater(RefillTick, GPS_Config.AMMO_REFILL_INTERVAL_MS, true);
        }

        Print(string.Format("GPS MUNICAO: jogador %1 muncao infinita %2", playerId, enabled));
        return enabled;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: registra viaturas spawnadas pelo mod. Chamado no spawn, mesmo
    // que a munição infinita ainda esteja desligada (para valer se ligar depois).
    static void TrackVehicle(IEntity vehicle)
    {
        if (!Replication.IsServer() || !vehicle)
            return;
        if (s_aVehicles.Find(vehicle) != -1)
            return;
        s_aVehicles.Insert(vehicle);
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillTick()
    {
        if (!Replication.IsServer())
            return;

        // A munição infinita só vale enquanto algum jogador a mantiver ligada
        // (Numpad7). Desligada, as viaturas também param de ser reabastecidas.
        if (s_aPlayers.Count() == 0)
            return;

        PlayerManager pm = GetGame().GetPlayerManager();
        if (pm)
        {
            foreach (int playerId : s_aPlayers)
            {
                IEntity player = pm.GetPlayerControlledEntity(playerId);
                if (!player)
                    continue;

                RefillHierarchy(player);

                // Veículo em que o jogador está (cobre qualquer viatura, não só
                // as spawnadas pelo mod).
                IEntity vehicle = GetVehicle(player);
                if (vehicle)
                    RefillHierarchy(vehicle);
            }
        }

        // Helicópteros e blindados spawnados pelo mod continuam com munição
        // infinita mesmo quando o jogador está a pé.
        for (int i = s_aVehicles.Count() - 1; i >= 0; i--)
        {
            IEntity vehicle = s_aVehicles[i];
            if (!vehicle)
            {
                s_aVehicles.Remove(i);
                continue;
            }

            RefillHierarchy(vehicle);
        }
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
    // Percorre o jogador/viatura e todos os filhos (torres, armas, slots).
    protected static void RefillHierarchy(IEntity entity)
    {
        if (!entity)
            return;

        // Evita visitar a mesma entidade duas vezes (slot + hierarquia) e
        // reabastecer foguetes em duplicidade.
        array<IEntity> visited = new array<IEntity>();
        RefillHierarchyRecursive(entity, visited);
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillHierarchyRecursive(IEntity entity, array<IEntity> visited)
    {
        if (!entity || visited.Find(entity) != -1)
            return;

        visited.Insert(entity);

        RefillOnEntity(entity, visited);

        IEntity child = entity.GetChildren();
        while (child)
        {
            RefillHierarchyRecursive(child, visited);
            child = child.GetSibling();
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillOnEntity(IEntity entity, array<IEntity> visited)
    {
        // Arma solta ou arma equipada em um compartimento/torre.
        BaseWeaponComponent weapon = BaseWeaponComponent.Cast(entity.FindComponent(BaseWeaponComponent));
        if (weapon)
            RefillWeapon(weapon);

        // Weapon manager (jogador ou torre de veículo).
        BaseWeaponManagerComponent manager = BaseWeaponManagerComponent.Cast(entity.FindComponent(BaseWeaponManagerComponent));
        if (manager)
        {
            array<BaseWeaponComponent> weapons = new array<BaseWeaponComponent>();
            manager.GetWeapons(weapons);
            foreach (BaseWeaponComponent managed : weapons)
                RefillWeapon(managed);
        }

        // Magazine solta no inventário.
        BaseMagazineComponent looseMag = BaseMagazineComponent.Cast(entity.FindComponent(BaseMagazineComponent));
        if (looseMag)
            FillMagazine(looseMag);

        // Lançador de foguetes como componente direto da entidade.
        RocketEjectorMuzzleComponent rockets = RocketEjectorMuzzleComponent.Cast(entity.FindComponent(RocketEjectorMuzzleComponent));
        if (rockets)
            RefillRockets(rockets);

        // Entidades presas em slots (rack de armas, pilones, canhões). Nem
        // sempre elas aparecem na hierarquia de filhos do veículo.
        SlotManagerComponent slotManager = SlotManagerComponent.Cast(entity.FindComponent(SlotManagerComponent));
        if (slotManager)
        {
            array<EntitySlotInfo> slotInfos = new array<EntitySlotInfo>();
            slotManager.GetSlotInfos(slotInfos);
            foreach (EntitySlotInfo slotInfo : slotInfos)
            {
                if (!slotInfo)
                    continue;

                IEntity attached = slotInfo.GetAttachedEntity();
                if (attached && attached != entity)
                    RefillHierarchyRecursive(attached, visited);
            }
        }

        // Torre: weapon manager e paiol próprio.
        TurretControllerComponent turret = TurretControllerComponent.Cast(entity.FindComponent(TurretControllerComponent));
        if (turret)
        {
            BaseWeaponManagerComponent turretManager = turret.GetWeaponManager();
            if (turretManager)
            {
                array<BaseWeaponComponent> turretWeapons = new array<BaseWeaponComponent>();
                turretManager.GetWeapons(turretWeapons);
                foreach (BaseWeaponComponent turretWeapon : turretWeapons)
                    RefillWeapon(turretWeapon);
            }

            RefillInventory(turret.GetInventoryManager(), entity, visited);
        }

        // Carregadores e armas dentro do inventário (jogador ou viatura).
        RefillInventory(InventoryStorageManagerComponent.Cast(entity.FindComponent(InventoryStorageManagerComponent)), entity, visited);
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillInventory(InventoryStorageManagerComponent inv, IEntity owner, array<IEntity> visited)
    {
        if (!inv)
            return;

        array<IEntity> items = new array<IEntity>();
        inv.GetItems(items, EStoragePurpose.PURPOSE_ANY);
        foreach (IEntity item : items)
        {
            if (!item || item == owner)
                continue;

            RefillHierarchyRecursive(item, visited);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillWeapon(BaseWeaponComponent weapon)
    {
        if (!weapon)
            return;

        BaseMagazineComponent mag = weapon.GetCurrentMagazine();
        if (mag)
            FillMagazine(mag);

        BaseMuzzleComponent current = weapon.GetCurrentMuzzle();
        if (current)
        {
            BaseMagazineComponent currentMag = current.GetMagazine();
            if (currentMag)
                FillMagazine(currentMag);
        }

        array<BaseMuzzleComponent> muzzles = new array<BaseMuzzleComponent>();
        weapon.GetMuzzlesList(muzzles);
        foreach (BaseMuzzleComponent muzzle : muzzles)
        {
            RocketEjectorMuzzleComponent rockets = RocketEjectorMuzzleComponent.Cast(muzzle);
            if (rockets)
                RefillRockets(rockets);
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void FillMagazine(BaseMagazineComponent mag)
    {
        if (!mag)
            return;

        int max = mag.GetMaxAmmoCount();
        if (max > 0 && mag.GetAmmoCount() < max)
            mag.SetAmmoCount(max);
    }

    //------------------------------------------------------------------------------------------------
    // Foguetes não ficam em magazine: cada cano precisa de uma entidade nova.
    // Mesmo fluxo do reabastecimento vanilla (SCR_VehicleWeaponSupportStationComponent):
    // o prefab do foguete vem de SCR_RocketEjectorMuzzleComponent.GetDefaultRocketPrefab().
    protected static void RefillRockets(RocketEjectorMuzzleComponent rockets)
    {
        int barrels = rockets.GetBarrelsCount();
        if (barrels <= 0)
            return;

        ResourceName projectileName = "";
        SCR_RocketEjectorMuzzleComponent scrRockets = SCR_RocketEjectorMuzzleComponent.Cast(rockets);
        if (scrRockets)
            projectileName = scrRockets.GetDefaultRocketPrefab();

        // Fallback para lançadores que não usam a classe SCR_ do vanilla.
        if (projectileName == "")
            projectileName = rockets.GetDefaultMagazineOrProjectileName();
        if (projectileName == "")
            return;

        Resource res = GPS_Resources.Get(projectileName);
        if (!res || !res.IsValid())
            return;

        for (int i = 0; i < barrels; i++)
        {
            if (!rockets.CanReloadBarrel(i))
                continue;

            IEntity projectile = GetGame().SpawnEntityPrefab(res);
            if (projectile)
                rockets.ReloadBarrel(i, projectile);
        }
    }
}
