//------------------------------------------------------------------------------------------------
// GPS_InfiniteAmmo.c
// Munição infinita ligada por Numpad7: jogador, helicópteros e blindados.
//
// A recarga roda no SERVIDOR (master), porque BaseMagazineComponent.SetAmmoCount()
// e RocketEjectorMuzzleComponent.ReloadBarrel() só têm efeito no master. O cliente
// apenas pede o toggle por RPC e recebe de volta o estado para o HUD.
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
        if (s_aPlayers.Count() == 0 && s_aVehicles.Count() == 0)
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

        foreach (IEntity vehicle : s_aVehicles)
        {
            if (vehicle)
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

        RefillOnEntity(entity);

        IEntity child = entity.GetChildren();
        while (child)
        {
            RefillHierarchy(child);
            child = child.GetSibling();
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void RefillOnEntity(IEntity entity)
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

        // Carregadores extras dentro do inventário do jogador.
        InventoryStorageManagerComponent inv = InventoryStorageManagerComponent.Cast(entity.FindComponent(InventoryStorageManagerComponent));
        if (inv)
        {
            array<IEntity> items = new array<IEntity>();
            inv.GetItems(items, EStoragePurpose.PURPOSE_ANY);
            foreach (IEntity item : items)
            {
                if (!item || item == entity)
                    continue;

                BaseMagazineComponent mag = BaseMagazineComponent.Cast(item.FindComponent(BaseMagazineComponent));
                if (mag)
                    FillMagazine(mag);

                BaseWeaponComponent itemWeapon = BaseWeaponComponent.Cast(item.FindComponent(BaseWeaponComponent));
                if (itemWeapon)
                    RefillWeapon(itemWeapon);

                RocketEjectorMuzzleComponent itemRockets = RocketEjectorMuzzleComponent.Cast(item.FindComponent(RocketEjectorMuzzleComponent));
                if (itemRockets)
                    RefillRockets(itemRockets);
            }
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
    // Mesmo fluxo do reabastecimento vanilla (SCR_VehicleWeaponSupportStationComponent).
    protected static void RefillRockets(RocketEjectorMuzzleComponent rockets)
    {
        int barrels = rockets.GetBarrelsCount();
        if (barrels <= 0)
            return;

        ResourceName projectileName = rockets.GetDefaultMagazineOrProjectileName();
        if (projectileName == "")
            return;

        Resource res = Resource.Load(projectileName);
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
