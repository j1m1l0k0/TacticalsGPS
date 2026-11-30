//------------------------------------------------------------------------------------------------
// GPS_Gear.c
// Entrega local de equipamento (Numpad0): fuzil Barrett M82 (mod workshop
// 5AC2954C784671B3) com mira Nightforce ATACR 7-35x56mm (workshop
// 669298777844A0C2) acoplada, equipado na mão, com a magazine cheia e
// carregadores extras também cheios.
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

        // Procura um slot de arma livre. Se nao houver, lembra o primeiro
        // slot ocupado para trocar a arma antiga (Numpad0 é um respawn).
        int slot = -1;
        IEntity oldWeapon = null;
        if (weaponStorage)
        {
            for (int i = 0; i < weaponStorage.GetSlotsCount(); i++)
            {
                InventoryStorageSlot s = weaponStorage.GetSlot(i);
                if (!s || s.IsLocked())
                    continue;

                IEntity attached = s.GetAttachedEntity();
                if (attached == null)
                {
                    slot = i;
                    break;
                }

                if (!oldWeapon)
                {
                    oldWeapon = attached;
                    slot = i;
                }
            }
        }

        // Troca segura: Guarda a arma atual antes de remove-la.
        if (oldWeapon && controller.GetCurrentItemInHands() == oldWeapon)
            controller.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedContextual, true);

        if (oldWeapon && inv.TryRemoveItemFromStorage(oldWeapon, weaponStorage))
            SCR_EntityHelper.DeleteEntityAndChildren(oldWeapon);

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
        GiveOptic(inv, weapon, player);

        controller.TryEquipRightHandItem(weapon, EEquipItemType.EEquipTypeWeapon, true);
        Print("GPS GEAR: Barrett M82 entregue com muncao cheia");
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

    //------------------------------------------------------------------------------------------------
    // Acopla a mira Nightforce no slot de optica da Barrett. Se o slot estiver
    // ocupado ou o mod nao estiver carregado, a mira vai para o deposito.
    protected static void GiveOptic(InventoryStorageManagerComponent inv, IEntity weapon, IEntity player)
    {
        Resource res = Resource.Load(GPS_Config.SNIPER_OPTIC_PREFAB);
        if (!res || !res.IsValid())
        {
            Print("GPS GEAR: mira Nightforce indisponivel (mod nao carregado?)");
            return;
        }

        EntitySpawnParams params = EntitySpawnParams();
        params.TransformMode = ETransformMode.WORLD;
        params.Transform[3] = player.GetOrigin();

        IEntity optic = GetGame().SpawnEntityPrefab(res, GetGame().GetWorld(), params);
        if (!optic)
            return;

        SCR_WeaponAttachmentsStorageComponent storage = SCR_WeaponAttachmentsStorageComponent.Cast(weapon.FindComponent(SCR_WeaponAttachmentsStorageComponent));
        if (storage)
        {
            for (int i = 0; i < storage.GetSlotsCount(); i++)
            {
                InventoryStorageSlot slot = storage.GetSlot(i);
                if (!slot || slot.IsLocked())
                    continue;

                // So o slot de optica aceita a mira. Os outros (lanterna,
                // bipod, etc.) aceitam qualquer item no CanStoreItem generico.
                AttachmentSlotComponent attachmentSlot = AttachmentSlotComponent.Cast(slot.GetParentContainer());
                if (!attachmentSlot || !attachmentSlot.CanSetAttachment(optic))
                    continue;

                if (inv.TryInsertItemInStorage(optic, storage, i))
                {
                    Print("GPS GEAR: mira Nightforce acoplada na Barrett");
                    return;
                }
            }
        }

        // Nao ha slot livre: deixa a mira no inventario para o jogador acoplar.
        inv.TryInsertItem(optic, EStoragePurpose.PURPOSE_DEPOSIT);
    }
}
