//------------------------------------------------------------------------------------------------
// GPS_EnemyRadar.c
// Detecção de NPCs hostis por proximidade.
//
// Usa o mesmo TagSystem dos nametags do jogo (consulta por esfera, barata),
// filtra por facção inimiga e mantém uma lista curta de entidades. A lista é
// renovada a cada GPS_Config.ENEMY_SCAN_INTERVAL; as posições são relidas no
// tick normal de 10 Hz para os pontos não ficarem "travados".
//
// Nada aqui roda a cada frame e nada é espelhado em rede: é puramente local.
//------------------------------------------------------------------------------------------------

class GPS_EnemyRadar
{
    protected ref array<IEntity> m_aEntities;
    protected ref array<vector> m_aPositions;
    protected float m_fScanTimer;
    protected TagSystem m_TagSystem;

    //------------------------------------------------------------------------------------------------
    bool Init()
    {
        if (m_aEntities)
            return true;

        ChimeraWorld world = ChimeraWorld.CastFrom(GetGame().GetWorld());
        if (!world)
            return false;

        m_TagSystem = TagSystem.Cast(world.FindSystem(TagSystem));
        if (!m_TagSystem)
            return false;

        m_aEntities = new array<IEntity>();
        m_aPositions = new array<vector>();
        m_fScanTimer = GPS_Config.ENEMY_SCAN_INTERVAL;
        return true;
    }

    //------------------------------------------------------------------------------------------------
    void Update(float dt, IEntity localPlayer)
    {
        if (!Init() || !localPlayer)
            return;

        m_fScanTimer += dt;
        if (m_fScanTimer >= GPS_Config.ENEMY_SCAN_INTERVAL)
        {
            m_fScanTimer = 0;
            Scan(localPlayer);
        }

        m_aPositions.Clear();
        foreach (IEntity ent : m_aEntities)
        {
            if (ent)
                m_aPositions.Insert(ent.GetOrigin());
        }
    }

    //------------------------------------------------------------------------------------------------
    protected void Scan(IEntity localPlayer)
    {
        m_aEntities.Clear();

        Faction myFaction = SCR_PlayerController.GetLocalControlledEntityFaction();
        if (!myFaction)
            return;

        array<IEntity> found = new array<IEntity>();
        m_TagSystem.GetTagsInRange(found, localPlayer.GetOrigin(), GPS_Config.ENEMY_SCAN_RANGE, ETagCategory.NameTag);

        foreach (IEntity ent : found)
        {
            if (m_aEntities.Count() >= GPS_Config.MAX_ENEMIES)
                break;
            if (!ent || ent == localPlayer)
                continue;

            SCR_ChimeraCharacter character = SCR_ChimeraCharacter.Cast(ent);
            if (!character)
                continue;

            Faction enemyFaction = character.GetFaction();
            if (!enemyFaction || !myFaction.IsFactionEnemy(enemyFaction))
                continue;

            SCR_CharacterControllerComponent controller = SCR_CharacterControllerComponent.Cast(character.GetCharacterController());
            if (controller && controller.GetLifeState() != ECharacterLifeState.ALIVE)
                continue;

            m_aEntities.Insert(ent);
        }
    }

    //------------------------------------------------------------------------------------------------
    int Count()
    {
        if (!m_aPositions)
            return 0;
        return m_aPositions.Count();
    }

    //------------------------------------------------------------------------------------------------
    vector Get(int index)
    {
        if (!m_aPositions || index < 0 || index >= m_aPositions.Count())
            return { 0, 0, 0 };
        return m_aPositions[index];
    }
}
