//------------------------------------------------------------------------------------------------
// GPS_PrefabResolver.c
// Resolve o ResourceName completo (com GUID) de veiculos, personagens e itens
// pelo catalogo de entidades (SCR_EntityCatalogManagerComponent). Nenhum GUID
// fica no codigo-fonte.
//
// Veiculos EXIGEM GUID no spawn. Personagens e itens aceitam caminho relativo,
// mas o motor imprime "Wrong GUID/name" no log a cada Resource.Load sem GUID —
// resolver pelo catalogo elimina esses avisos. Se o catalogo do tipo/faccao nao
// tiver o prefab, devolvemos o caminho original (o Resource.Load por caminho
// continua funcionando).
//------------------------------------------------------------------------------------------------

class GPS_PrefabResolver
{
    // Cache das resolucoes: o catalogo so e varrido uma vez por prefab.
    protected static ref map<string, ResourceName> s_mResolved;

    //------------------------------------------------------------------------------------------------
    // Veiculo: nome do arquivo (ex.: "BTR70.et") no catalogo da faccao.
    static ResourceName Resolve(string factionKey, string fileName)
    {
        return ResolveInCatalog(EEntityCatalogType.VEHICLE, factionKey, fileName);
    }

    //------------------------------------------------------------------------------------------------
    // Personagem (bots, pilotos, motoristas).
    static ResourceName ResolveCharacter(string factionKey, string fileName)
    {
        return ResolveInCatalog(EEntityCatalogType.CHARACTER, factionKey, fileName);
    }

    //------------------------------------------------------------------------------------------------
    // Item de inventario (armas, carregadores, lunetas).
    static ResourceName ResolveItem(string factionKey, string fileName)
    {
        return ResolveInCatalog(EEntityCatalogType.ITEM, factionKey, fileName);
    }

    //------------------------------------------------------------------------------------------------
    // Recebe o ResourceName da config (caminho relativo, sem GUID) e devolve o
    // nome completo com GUID pelo catalogo do tipo informado. Se o prefab ja
    // tem GUID, a faccao e desconhecida ou nao foi encontrado, devolve o
    // original.
    static ResourceName ResolvePrefab(EEntityCatalogType type, SCR_Faction faction, ResourceName prefab)
    {
        if (prefab == "" || !faction || prefab.IndexOf("{") == 0)
            return prefab;

        string fileName = prefab;
        int slash = prefab.LastIndexOf("/");
        if (slash >= 0)
            fileName = prefab.Substring(slash + 1, prefab.Length() - slash - 1);

        ResourceName resolved = ResolveInCatalog(type, faction.GetFactionKey(), fileName);
        if (resolved != "")
            return resolved;

        return prefab;
    }

    //------------------------------------------------------------------------------------------------
    protected static ResourceName ResolveInCatalog(EEntityCatalogType type, string factionKey, string fileName)
    {
        if (fileName == "")
            return "";

        if (!s_mResolved)
            s_mResolved = new map<string, ResourceName>();

        string key = string.Format("%1|%2|%3", typename.EnumToString(EEntityCatalogType, type), factionKey, fileName);
        ResourceName cached = s_mResolved.Get(key);
        if (cached != "")
            return cached;

        SCR_EntityCatalogManagerComponent mgr = SCR_EntityCatalogManagerComponent.GetInstance();
        if (!mgr)
            return "";

        ResourceName found = "";
        if (factionKey != "")
        {
            SCR_EntityCatalog factionCatalog = mgr.GetFactionEntityCatalogOfType(type, factionKey, false);
            if (factionCatalog)
                found = FindInCatalog(factionCatalog, fileName);
        }

        if (found == "")
        {
            SCR_EntityCatalog general = mgr.GetEntityCatalogOfType(type, false);
            if (general)
                found = FindInCatalog(general, fileName);
        }

        // So cacheia acerto: o catalogo inicializa depois do inicio da partida
        // e um "nao achei" hoje nao significa que o prefab nao esteja la depois.
        if (found != "")
            s_mResolved.Set(key, found);

        return found;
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
