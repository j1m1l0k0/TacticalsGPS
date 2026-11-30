//------------------------------------------------------------------------------------------------
// GPS_PrefabResolver.c
// Resolve o ResourceName completo (com GUID) de veiculos pelo catalogo de
// entidades da faccao (US.conf / USSR.conf). Evita fixar GUIDs no codigo e
// corrige o spawn: veiculos exigem GUID, diferente de personagens.
//------------------------------------------------------------------------------------------------

class GPS_PrefabResolver
{
    //------------------------------------------------------------------------------------------------
    static ResourceName Resolve(string factionKey, string fileName)
    {
        SCR_EntityCatalogManagerComponent mgr = SCR_EntityCatalogManagerComponent.GetInstance();
        if (!mgr)
            return "";

        SCR_EntityCatalog catalog = mgr.GetFactionEntityCatalogOfType(EEntityCatalogType.VEHICLE, factionKey, false);
        if (catalog)
        {
            ResourceName found = FindInCatalog(catalog, fileName);
            if (found != "")
                return found;
        }

        SCR_EntityCatalog general = mgr.GetEntityCatalogOfType(EEntityCatalogType.VEHICLE, false);
        if (general)
            return FindInCatalog(general, fileName);

        return "";
    }

    //------------------------------------------------------------------------------------------------
    protected static ResourceName FindInCatalog(SCR_EntityCatalog catalog, string fileName)
    {
        array<SCR_EntityCatalogEntry> entries = {};
        catalog.GetEntityList(entries);

        foreach (SCR_EntityCatalogEntry entry : entries)
        {
            ResourceName prefab = entry.GetPrefab();
            if (prefab == "")
                continue;

            // Formato: {GUID}Caminho/Arquivo.et
            int slash = prefab.LastIndexOf("/");
            if (slash < 0)
                continue;

            string name = prefab.Substring(slash + 1, prefab.Length() - slash - 1);
            if (name == fileName)
                return prefab;
        }

        return "";
    }
}
