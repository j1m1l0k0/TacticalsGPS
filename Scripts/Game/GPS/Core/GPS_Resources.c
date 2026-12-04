//------------------------------------------------------------------------------------------------
// GPS_Resources.c
// Cache de Resources carregados por caminho.
//
// O ResourceDB aceita ResourceName so com caminho (sem GUID), mas o motor
// imprime "Wrong GUID/name" no log a CADA Resource.Load. Como os waypoints de
// IA sao criados a cada ordem (seguir, embarcar, mover), isso inundava o
// error.log com o mesmo erro dezenas de vezes por sessao.
//
// Aqui o Resource e carregado UMA vez e reutilizado nas chamadas seguintes —
// o mesmo padrao do vanilla (SCR_ArsenalItem.m_ItemResource,
// SCR_BaseDestructionPhase.m_ResourceCache). Pode aparecer 1 aviso por caminho
// na primeira carga da sessao; depois, nada.
//------------------------------------------------------------------------------------------------

class GPS_Resources
{
    protected static ref map<string, ref Resource> s_mCache;

    //------------------------------------------------------------------------------------------------
    // Devolve o Resource do caminho, carregando apenas na primeira vez.
    static Resource Get(ResourceName path)
    {
        if (path == "")
            return null;

        if (!s_mCache)
            s_mCache = new map<string, ref Resource>();

        Resource cached = s_mCache.Get(path);
        if (cached && cached.IsValid())
            return cached;

        Resource res = Resource.Load(path);
        if (res && res.IsValid())
            s_mCache.Set(path, res);

        return res;
    }
}
