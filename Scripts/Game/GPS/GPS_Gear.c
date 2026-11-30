//------------------------------------------------------------------------------------------------
// GPS_Gear.c
// Entrega local de equipamento (Numpad0): fuzil SVD com mira PSO, equipado na
// mão, com a magazine cheia e carregadores extras também cheios.
//
// Tudo usa APIs públicas do vanilla: Resource.Load + SpawnEntityPrefab e
// InventoryStorageManagerComponent. Nenhum GUID é exigido no código: os prefabs
// são referenciados pelo caminho, que o Resource.Load resolve pelo ResourceDB.
//
// IMPORTANTE: a alteração é local (cliente). Em partida multiplayer autoritativa
// o servidor pode rejeitar a inserção no inventário.
//------------------------------------------------------------------------------------------------

class GPS_Gear
{
    //------------------------------------------------------------------------------------------------
    static bool GiveSniper(IEntity player)
    {
        if (!player)
            return false;

        SCR_InventoryStorageManagerComponent inv = SCR_InventoryStorageManagerComponent.Cast(player.FindComponent(SCR_InventoryStorageManagerComponent));
        if (!inv)
        {
            Print("GPS GEAR: sem InventoryStorageManager");
            return false;
        }

        CharacterControllerComponent controller = CharacterControllerComponent.Cast(player.FindComponent(CharacterControllerComponent));
        if (!controller)
        {
            Print("GPS GEAR: sem CharacterControllerComponent");
            return false;
        }

        EquipedWeaponStorageComponent weaponStorage = EquipedWeaponStorageComponent.Cast(player.FindComponent(EquipedWeaponStorageComponent));

        // Procura um slot de arma livre; se não houver, usa o depósito e troca.
        int slot = -1;
        if (weaponStorage)
        {
            for (int i = 0; i < weaponStorage.GetSlotsCount(); i++)
            {
                InventoryStorageSlot s = weaponStorage.GetSlot(i);
                if (!s || s.IsLocked())
                    continue;

                if (s.GetAttachedEntity() == null)
                {
                    slot = i;
                    break;
                }
            }
        }

        Resource res = Resource.Load(GPS_Config.SNIPER_PREFAB);
        if (!res || !res.IsValid())
        {
            Print("GPS GEAR: prefab da arma invalido");
            return false;
        }

        EntitySpawnParams params = EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = player.GetOrigin();

        IEntity weapon = GetGame().SpawnEntityPrefab(res, GetGame().GetWorld(), params);
        if (!weapon)
            return false;

        bool inserted;
        if (slot >= 0)
            inserted = inv.TryInsertItemInStorage(weapon, weaponStorage, slot);
        else
            inserted = inv.TryInsertItem(weapon, EStoragePurpose.PURPOSE_DEPOSIT);

        if (!inserted)
        {
            Print("GPS GEAR: nao conseguiu inserir a arma no inventario");
            return false;
        }

        FillWeaponAmmo(weapon);
        GiveMagazines(inv, player);

        controller.TryEquipRightHandItem(weapon, EEquipItemType.EEquipTypeWeapon, true);
        Print("GPS GEAR: SVD PSO entregue com muncao cheia");
        return true;
    }

    //------------------------------------------------------------------------------------------------
    protected static void FillWeaponAmmo(IEntity weapon)
    {
        BaseWeaponManagerComponent wm = BaseWeaponManagerComponent.Cast(weapon.FindComponent(BaseWeaponManagerComponent));
        if (!wm)
            return;

        array<BaseWeaponComponent> weapons = new array<BaseWeaponComponent>();
        wm.GetWeapons(weapons);

        foreach (BaseWeaponComponent w : weapons)
        {
            BaseMagazineComponent mag = w.GetCurrentMagazine();
            if (mag)
                mag.SetAmmoCount(mag.GetMaxAmmoCount());
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void GiveMagazines(InventoryStorageManagerComponent inv, IEntity player)
    {
        Resource res = Resource.Load(GPS_Config.SNIPER_MAG_PREFAB);
        if (!res || !res.IsValid())
            return;

        for (int i = 0; i < GPS_Config.SNIPER_MAG_COUNT; i++)
        {
            EntitySpawnParams params = EntitySpawnParams();
            params.TransformMode = ETransformMode.WORLD;
            params.Transform[3] = player.GetOrigin();

            IEntity mag = GetGame().SpawnEntityPrefab(res, GetGame().GetWorld(), params);
            if (!mag)
                continue;

            BaseMagazineComponent comp = BaseMagazineComponent.Cast(mag.FindComponent(BaseMagazineComponent));
            if (comp)
                comp.SetAmmoCount(comp.GetMaxAmmoCount());

            inv.TryInsertItem(mag, EStoragePurpose.PURPOSE_DEPOSIT);
        }
    }
}
