//------------------------------------------------------------------------------------------------
// GPS_Gear.c
// Entrega local de equipamento (tecla "/" do numpad = KC_DIVIDE, action GPS_Gear):
// fuzil NATIVO M21 SWS (Prefabs/Weapons/Rifles/M14/Rifle_M21.et) equipado na mao,
// luneta ARTII (a luneta dedicada do M21) acoplada no slot de otica, 1 carregador
// 7.62x51mm 20rnd M61 AP (perfurante) dentro da arma e 5 carregadores extras de
// M61 AP no colete/mochila do jogador.
//
// SUBSTITUICAO DA VERSAO ANTIGA: antes era a Barrett M82 de mod externo
// (Rifle_BaconBarrettM82.et) + mira Nightforce de workshop. Os paths de mod
// externo quebravam quando outro addon criava conflito de nome no ResourceDB
// ("Failed to open" no Resource.Load). Agora tudo e vanilla, por caminho
// relativo, sem GUID no codigo.
//
// Tudo usa APIs publicas do vanilla: Resource.Load + SpawnEntityPrefab,
// SCR_InventoryStorageManagerComponent, EquipedWeaponStorageComponent e
// CharacterControllerComponent.ReloadWeaponWith.
//
// IMPORTANTE: a alteracao e local (cliente). Em partida multiplayer autoritativa
// o servidor pode rejeitar a insercao no inventario.
//------------------------------------------------------------------------------------------------

class GPS_Gear
{
    //------------------------------------------------------------------------------------------------
    // Entrega o M21 SWS com luneta e 6x M61 AP (1 na arma + 5 extras).
    static bool GiveM21(IEntity player)
    {
        if (!player)
            return false;

        // Faccao do jogador: usada para resolver os prefabs pelo catalogo de
        // itens (nome completo com GUID, sem aviso "Wrong GUID/name" no log).
        SCR_Faction faction = null;
        SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(player);
        if (ch)
            faction = SCR_Faction.Cast(ch.GetFaction());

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
        // slot ocupado para trocar a arma antiga ("/" do numpad e um respawn).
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

        // Troca segura: guarda a arma atual antes de remove-la.
        if (oldWeapon && controller.GetCurrentItemInHands() == oldWeapon)
            controller.TryEquipRightHandItem(null, EEquipItemType.EEquipTypeUnarmedContextual, true);

        if (oldWeapon && inv.TryRemoveItemFromStorage(oldWeapon, weaponStorage))
            SCR_EntityHelper.DeleteEntityAndChildren(oldWeapon);

        //------------------------------------------------------------------------------------------------
        // VERIFICACAO DE SEGURANCA: se o caminho antigo da Barrett (mod externo)
        // ainda estiver referenciado em algum lugar, o Resource.Load falha aqui
        // e a gente sai sem spawnar nada (evita NULL pointer no SpawnEntityPrefab).
        ResourceName riflePrefab = GPS_PrefabResolver.ResolvePrefab(EEntityCatalogType.ITEM, faction, GPS_Config.GEAR_RIFLE_PREFAB);
        Resource res = GPS_Resources.Get(riflePrefab);
        if (!res || !res.IsValid())
        {
            Print("GPS GEAR: prefab do fuzil invalido: " + riflePrefab);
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

        // Equipa no slot primario / mao direita do personagem.
        controller.TryEquipRightHandItem(weapon, EEquipItemType.EEquipTypeWeapon, true);

        // Luneta potente no slot de otica (vem antes da municao para a arma
        // ja estar pronta quando o carregador entrar).
        GiveOptic(inv, weapon, player, faction);

        // 6 carregadores M61 AP no inventario; o primeiro vai para DENTRO da
        // arma (com retry, porque TryEquipRightHandItem leva alguns frames para
        // a arma aparecer em GetCurrentItemInHands()).
        IEntity firstMag = GiveMagazines(inv, player, faction);
        if (firstMag)
            GetGame().GetCallqueue().CallLater(TryLoadMagIntoWeapon, 400, false, controller, weapon, firstMag, 10);

        Print("GPS GEAR: M21 SWS entregue com luneta + " + GPS_Config.GEAR_MAG_COUNT + "x M61 AP");
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // Coloca o primeiro carregador dentro da arma assim que ela estiver na mao.
    // Reagenda a si mesmo enquanto a arma nao estiver em GetCurrentItemInHands().
    static protected void TryLoadMagIntoWeapon(CharacterControllerComponent controller, IEntity weapon, IEntity mag, int retries)
    {
        if (!controller || !weapon || !mag)
            return;

        if (controller.GetCurrentItemInHands() != weapon)
        {
            if (retries > 0)
                GetGame().GetCallqueue().CallLater(TryLoadMagIntoWeapon, 300, false, controller, weapon, mag, retries - 1);
            else
                Print("GPS GEAR: arma nao ficou na mao a tempo; M61 AP ficou no colete");
            return;
        }

        if (controller.ReloadWeaponWith(mag))
        {
            FillWeaponAmmo(weapon);
            Print("GPS GEAR: 1x M61 AP dentro da arma, cheia");
        }
        else
        {
            Print("GPS GEAR: ReloadWeaponWith falhou; M61 AP ficou no colete");
        }
    }

    //------------------------------------------------------------------------------------------------
    // Enche o carregador que esta dentro da arma (so funciona no master; em
    // campanha local o jogador e o master do proprio inventario).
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
    // Spawna GEAR_MAG_COUNT carregadores 7.62x51mm M61 AP cheios no inventario do
    // jogador (colete/mochila). Retorna o PRIMEIRO carregador inserido, que o
    // chamador manda para dentro da arma via TryLoadMagIntoWeapon.
    protected static IEntity GiveMagazines(InventoryStorageManagerComponent inv, IEntity player, SCR_Faction faction)
    {
        ResourceName magPrefab = GPS_PrefabResolver.ResolvePrefab(EEntityCatalogType.ITEM, faction, GPS_Config.GEAR_MAG_PREFAB);
        Resource res = GPS_Resources.Get(magPrefab);
        if (!res || !res.IsValid())
        {
            Print("GPS GEAR: prefab do carregador M61 AP invalido: " + magPrefab);
            return null;
        }

        IEntity firstMag = null;
        for (int i = 0; i < GPS_Config.GEAR_MAG_COUNT; i++)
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

            if (!inv.TryInsertItem(mag, EStoragePurpose.PURPOSE_DEPOSIT))
            {
                Print("GPS GEAR: inventario cheio, carregador extra descartado");
                SCR_EntityHelper.DeleteEntityAndChildren(mag);
                continue;
            }

            if (!firstMag)
                firstMag = mag;
        }

        return firstMag;
    }

    //------------------------------------------------------------------------------------------------
    // Acopla a luneta no slot de otica da arma. Tenta a ARTII (luneta dedicada do
    // M21, reticula de longo alcance) e, se o slot nao aceitar, a UK59 4x8.
    // Se nenhuma couber, a luneta fica no inventario para acoplar manualmente.
    protected static void GiveOptic(InventoryStorageManagerComponent inv, IEntity weapon, IEntity player, SCR_Faction faction)
    {
        ResourceName optics[2];
        optics[0] = GPS_PrefabResolver.ResolvePrefab(EEntityCatalogType.ITEM, faction, GPS_Config.GEAR_OPTIC_PREFAB);
        optics[1] = GPS_PrefabResolver.ResolvePrefab(EEntityCatalogType.ITEM, faction, GPS_Config.GEAR_OPTIC_PREFAB_ALT);

        SCR_WeaponAttachmentsStorageComponent storage = SCR_WeaponAttachmentsStorageComponent.Cast(weapon.FindComponent(SCR_WeaponAttachmentsStorageComponent));
        if (!storage)
            return;

        for (int o = 0; o < 2; o++)
        {
            Resource res = GPS_Resources.Get(optics[o]);
            if (!res || !res.IsValid())
                continue;

            EntitySpawnParams params = EntitySpawnParams();
            params.TransformMode = ETransformMode.WORLD;
            params.Transform[3] = player.GetOrigin();

            IEntity optic = GetGame().SpawnEntityPrefab(res, GetGame().GetWorld(), params);
            if (!optic)
                continue;

            for (int i = 0; i < storage.GetSlotsCount(); i++)
            {
                InventoryStorageSlot slot = storage.GetSlot(i);
                if (!slot || slot.IsLocked())
                    continue;

                // So o slot de otica aceita a luneta. Os outros (lanterna,
                // bipod, etc.) aceitam qualquer item no CanStoreItem generico.
                AttachmentSlotComponent attachmentSlot = AttachmentSlotComponent.Cast(slot.GetParentContainer());
                if (!attachmentSlot || !attachmentSlot.CanSetAttachment(optic))
                    continue;

                if (inv.TryInsertItemInStorage(optic, storage, i))
                {
                    Print("GPS GEAR: luneta acoplada no slot de otica: " + optics[o]);
                    return;
                }
            }

            // Nao coube em nenhum slot: deixa no inventario.
            inv.TryInsertItem(optic, EStoragePurpose.PURPOSE_DEPOSIT);
        }

        Print("GPS GEAR: nenhuma luneta coube no slot de otica");
    }
}
