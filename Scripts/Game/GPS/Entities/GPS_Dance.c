//------------------------------------------------------------------------------------------------
// GPS_Dance.c
// Numpad9: soldados IA comecam a dancar em estilos aleatorios.
//
// O vanilla nao tem clipes de danca. A coreografia e feita com a engine e com
// a fisica do jogo:
//   - CharacterController (SetMovement, SetHeadingAngle, SetJump,
//     SetStanceChange, SetDynamicStance, SetWantedLeaning);
//   - emotes de loitering (CHEERING, BOOING, SIGN_HOLDING) para os estilos
//     de "torcida";
//   - ragdoll + PhysicsRagdoll com impulsos pequenos para um "breakdance"
//     lento no chao.
//
// A danca roda em CAMERA LENTA: movimento, giros e compassos usam valores
// baixos de proposito. Nada de giros de 360 graus por segundo, pulos em todo
// compasso ou ragdoll arremessado para o ar.
//
// Tudo roda no SERVIDOR: a IA e server-authoritative, entao o cliente apenas
// pede o toggle por RPC. A IA de cada soldado e desativada enquanto ele danca
// e reativada ao desligar. O dano e desativado durante a danca para que os
// tombos do ragdoll nao matem os dançarinos.
//
// O tick usa CallLater a 10 Hz (GPS_Config.DANCE_TICK_MS), sem trabalho por
// frame. A lista e refeita a cada 5 s para incluir IA que apareca depois.
//------------------------------------------------------------------------------------------------

enum GPS_EDanceStyle
{
    CHEER,
    BOO,
    SIGN,
    ROBOT,
    TORNADO,
    HOP,
    ROLLER,
    MOONWALK,
    RAGDOLL,
    COUNT
}

//------------------------------------------------------------------------------------------------
// Estado individual de um soldado que esta dancando.
//------------------------------------------------------------------------------------------------
class GPS_DanceDancer
{
    RplId m_Id;
    int m_iStyle;
    int m_iMoveDir;
    int m_iPhase;
    int m_iJumpHold;
    int m_iLoiterAttempts;
    float m_fActionTimer;
    float m_fMoveSpeed;
    float m_fSpinSpeed;
    float m_fLoiterGrace;
    float m_fRagdollTimer;
    float m_fRagdollRefresh;
    float m_fGroovePhase;
    float m_fGrooveSpeed;
    bool m_bAIWasActive;
    bool m_bDamageWasEnabled;
    bool m_bRagdollActive;

    //------------------------------------------------------------------------------------------------
    void GPS_DanceDancer(RplId id, int style)
    {
        m_Id = id;
        m_iStyle = style;
        m_iMoveDir = 1;
        if (Math.RandomInt(0, 2) == 0)
            m_iMoveDir = -1;

        m_iPhase = 0;
        m_iJumpHold = 0;
        m_iLoiterAttempts = 0;
        m_fActionTimer = Math.RandomFloat(1.0, 2.0);
        m_fMoveSpeed = 0;
        m_fSpinSpeed = 0;
        m_fLoiterGrace = 0;
        m_fRagdollTimer = 0;
        m_fRagdollRefresh = 0;
        // Cada soldado tem um compasso proprio, mas todos bem lentos.
        m_fGroovePhase = Math.RandomFloat(0, Math.PI2);
        m_fGrooveSpeed = Math.RandomFloat(0.55, 0.85);
        m_bAIWasActive = false;
        m_bDamageWasEnabled = false;
        m_bRagdollActive = false;
    }
}

//------------------------------------------------------------------------------------------------
class GPS_Dance
{
    // Os valores 9/10/11 vem de SCR_M_ELoiteringType.c (modded enum do
    // vanilla). Usamos os numeros diretamente porque o compilador do addon
    // nao ve os valores adicionados pelo modded enum da biblioteca do jogo.
    protected static const int LOITER_NONE = 0;
    protected static const int LOITER_CHEERING = 9;
    protected static const int LOITER_BOOING = 10;
    protected static const int LOITER_SIGN_HOLDING = 11;

    protected static ref array<ref GPS_DanceDancer> s_aDancers = new array<ref GPS_DanceDancer>();
    protected static bool s_bActive;
    protected static bool s_bTicking;
    protected static int s_iOwnerPlayer;
    protected static float s_fRescanTimer;

    //------------------------------------------------------------------------------------------------
    static bool IsActive()
    {
        return s_bActive;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: liga/desliga a danca. Retorna o novo estado para o HUD do
    // cliente que pediu o toggle.
    static bool ToggleForPlayer(int playerId)
    {
        if (!Replication.IsServer() || playerId < 1)
            return false;

        if (s_bActive)
        {
            StopAll();
            return false;
        }

        PlayerManager pm = GetGame().GetPlayerManager();
        if (!pm)
            return false;

        IEntity player = pm.GetPlayerControlledEntity(playerId);
        if (!player)
            return false;

        s_aDancers.Clear();
        AddDancersAround(player);

        if (s_aDancers.Count() == 0)
        {
            Print("GPS DANCA: nenhum soldado IA valido no raio configurado.");
            return false;
        }

        s_bActive = true;
        s_iOwnerPlayer = playerId;
        s_fRescanTimer = 5.0;

        if (!s_bTicking)
        {
            s_bTicking = true;
            GetGame().GetCallqueue().CallLater(Tick, GPS_Config.DANCE_TICK_MS, true);
        }

        Print(string.Format("GPS DANCA: %1 soldados IA comecaram a dancar.", s_aDancers.Count()));
        return true;
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: encerra a danca e devolve os soldados ao comportamento normal.
    protected static void StopAll()
    {
        foreach (GPS_DanceDancer dancer : s_aDancers)
            StopDancer(dancer);

        s_aDancers.Clear();
        s_bActive = false;
        s_iOwnerPlayer = 0;
        s_fRescanTimer = 0;

        Print("GPS DANCA: soldados IA voltaram ao comportamento normal.");
    }

    //------------------------------------------------------------------------------------------------
    // SERVIDOR: tick de 10 Hz. So percorre a lista enquanto a danca estiver
    // ligada; depois disso o CallLater repetido apenas sai no primeiro if.
    protected static void Tick()
    {
        if (!Replication.IsServer())
            return;
        if (!s_bActive || !s_aDancers || s_aDancers.Count() == 0)
            return;

        float dt = GPS_Config.DANCE_TICK_MS / 1000.0;

        s_fRescanTimer -= dt;
        if (s_fRescanTimer <= 0)
        {
            s_fRescanTimer = 5.0;
            PlayerManager pm = GetGame().GetPlayerManager();
            IEntity owner = null;
            if (pm && s_iOwnerPlayer > 0)
                owner = pm.GetPlayerControlledEntity(s_iOwnerPlayer);
            if (owner)
                AddDancersAround(owner);
        }

        for (int i = s_aDancers.Count() - 1; i >= 0; i--)
        {
            GPS_DanceDancer dancer = s_aDancers[i];
            IEntity ent = GPS_AICrew.ResolveEntity(dancer.m_Id);
            SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
            if (!ch)
            {
                s_aDancers.Remove(i);
                continue;
            }

            SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(ch.GetCharacterController());
            if (!ctrl)
            {
                StopDancer(dancer);
                s_aDancers.Remove(i);
                continue;
            }

            ECharacterLifeState life = ctrl.GetLifeState();
            if (life == ECharacterLifeState.DEAD || ch.IsInVehicle())
            {
                StopDancer(dancer);
                s_aDancers.Remove(i);
                continue;
            }

            // Durante o ragdoll o personagem entra em estado de "unconscious"
            // visual; nao podemos descarta-lo por isso.
            if (!dancer.m_bRagdollActive && (life != ECharacterLifeState.ALIVE || ctrl.IsUnconscious()))
            {
                StopDancer(dancer);
                s_aDancers.Remove(i);
                continue;
            }

            TickDancer(dancer, ch, ctrl, dt);
        }

        if (s_aDancers.Count() == 0)
        {
            s_bActive = false;
            s_iOwnerPlayer = 0;
            s_fRescanTimer = 0;
        }
    }

    //------------------------------------------------------------------------------------------------
    // Adiciona soldados IA validos ao redor do jogador. Mantem os mais
    // proximos quando a quantidade passa do limite.
    protected static void AddDancersAround(IEntity center)
    {
        if (!center)
            return;

        AIWorld aiWorld = GetGame().GetAIWorld();
        if (!aiWorld)
            return;

        array<AIAgent> agents = {};
        aiWorld.GetAIAgents(agents);

        PlayerManager pm = GetGame().GetPlayerManager();
        vector centerPos = center.GetOrigin();
        float maxDistSq = GPS_Config.DANCE_RADIUS * GPS_Config.DANCE_RADIUS;

        array<RplId> ids = {};
        array<float> dists = {};

        foreach (AIAgent agent : agents)
        {
            if (!agent)
                continue;

            IEntity ent = agent.GetControlledEntity();
            SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
            if (!ch)
                continue;

            // Nunca dance um personagem controlado por jogador.
            if (pm && pm.GetPlayerIdFromControlledEntity(ent) > 0)
                continue;

            SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(ch.GetCharacterController());
            if (!ctrl || ctrl.IsPlayerControlled())
                continue;
            if (ctrl.GetLifeState() != ECharacterLifeState.ALIVE || ctrl.IsUnconscious())
                continue;
            if (ch.IsInVehicle())
                continue;

            RplComponent rpl = ch.GetRplComponent();
            if (!rpl)
                continue;

            RplId id = rpl.Id();
            if (!id || !id.IsValid())
                continue;
            if (FindDancer(id))
                continue;

            float distSq = vector.DistanceSqXZ(centerPos, ent.GetOrigin());
            if (distSq > maxDistSq)
                continue;

            ids.Insert(id);
            dists.Insert(distSq);
        }

        while (ids.Count() > 0 && s_aDancers.Count() + ids.Count() > GPS_Config.DANCE_MAX_DANCERS)
        {
            int farthest = 0;
            for (int i = 1; i < dists.Count(); i++)
            {
                if (dists[i] > dists[farthest])
                    farthest = i;
            }

            ids.Remove(farthest);
            dists.Remove(farthest);
        }

        if (ids.Count() == 0)
            return;

        foreach (RplId id : ids)
        {
            GPS_DanceDancer dancer = new GPS_DanceDancer(id, PickStyle());
            s_aDancers.Insert(dancer);
            ApplyStyle(dancer);
        }

        if (s_bActive)
            Print(string.Format("GPS DANCA: %1 novos soldados entraram na danca.", ids.Count()));
    }

    //------------------------------------------------------------------------------------------------
    protected static GPS_DanceDancer FindDancer(RplId id)
    {
        foreach (GPS_DanceDancer dancer : s_aDancers)
        {
            if (dancer.m_Id == id)
                return dancer;
        }

        return null;
    }

    //------------------------------------------------------------------------------------------------
    // Sorteio com peso: a maioria fica nos estilos de danca em pe; o ragdoll
    // (o mais caotico) aparece raramente.
    protected static int PickStyle()
    {
        int roll = Math.RandomInt(0, 100);

        if (roll < 16)
            return GPS_EDanceStyle.CHEER;
        if (roll < 32)
            return GPS_EDanceStyle.BOO;
        if (roll < 48)
            return GPS_EDanceStyle.SIGN;
        if (roll < 60)
            return GPS_EDanceStyle.ROBOT;
        if (roll < 71)
            return GPS_EDanceStyle.TORNADO;
        if (roll < 81)
            return GPS_EDanceStyle.HOP;
        if (roll < 89)
            return GPS_EDanceStyle.ROLLER;
        if (roll < 96)
            return GPS_EDanceStyle.MOONWALK;

        return GPS_EDanceStyle.RAGDOLL;
    }

    //------------------------------------------------------------------------------------------------
    // Aplica o estilo sorteado. Desliga a IA e o dano (os tombos nao podem
    // matar o dançarino) e prepara a coreografia.
    protected static void ApplyStyle(GPS_DanceDancer dancer)
    {
        IEntity ent = GPS_AICrew.ResolveEntity(dancer.m_Id);
        SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
        if (!ch)
            return;

        SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(ch.GetCharacterController());
        if (!ctrl)
            return;

        DeactivateAI(dancer, ch);
        DisableDamage(dancer, ch);

        ResetController(ctrl);

        int loiter = GetLoiterType(dancer.m_iStyle);
        if (loiter != LOITER_NONE)
        {
            dancer.m_fLoiterGrace = 2.5;
            dancer.m_iLoiterAttempts = 0;
            ctrl.StartLoitering(null, loiter, true, false, false);
            return;
        }

        SetupProcedural(dancer, ctrl);
    }

    //------------------------------------------------------------------------------------------------
    // Parametros iniciais de cada estilo fisico. Os valores sao baixos de
    // proposito: a danca inteira deve lembrar camera lenta.
    protected static void SetupProcedural(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl)
    {
        dancer.m_iPhase = 0;
        dancer.m_fActionTimer = Math.RandomFloat(1.0, 2.0);
        dancer.m_fMoveSpeed = 0.25;
        dancer.m_fSpinSpeed = 0;
        ctrl.SetWantedLeaning(0);
        ctrl.SetBanking(0);
        ctrl.SetDynamicStance(1.0);

        if (dancer.m_iStyle == GPS_EDanceStyle.ROBOT)
        {
            dancer.m_fMoveSpeed = 0.22;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.TORNADO)
        {
            // Uma volta completa leva ~6 s.
            dancer.m_fMoveSpeed = 0.18;
            dancer.m_fSpinSpeed = Math.RandomFloat(52.0, 72.0);
            if (Math.RandomInt(0, 2) == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.HOP)
        {
            dancer.m_fMoveSpeed = 0.24;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.ROLLER)
        {
            // Giro lento de "disco", sem rolamento no chao.
            dancer.m_fMoveSpeed = 0.18;
            dancer.m_fSpinSpeed = Math.RandomFloat(30.0, 46.0);
            if (Math.RandomInt(0, 2) == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.MOONWALK)
        {
            dancer.m_fMoveSpeed = 0.22;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.RAGDOLL)
        {
            dancer.m_fMoveSpeed = 0;
            StartRagdoll(dancer, ctrl, Math.RandomFloat(7.0, 10.0));
            return;
        }

        dancer.m_iStyle = GPS_EDanceStyle.ROBOT;
        dancer.m_fMoveSpeed = 0.22;
    }

    //------------------------------------------------------------------------------------------------
    protected static void TickDancer(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch, SCR_CharacterControllerComponent ctrl, float dt)
    {
        if (dancer.m_bRagdollActive)
        {
            TickRagdoll(dancer, ch, ctrl, dt);
            return;
        }

        int loiter = GetLoiterType(dancer.m_iStyle);

        // Estilos de torcida: o emote roda sozinho. Se nao iniciar, tenta de
        // novo e depois cai para um estilo fisico para nao ficar parado.
        if (loiter != LOITER_NONE)
        {
            TickJumpRoll(dancer, ctrl);

            if (ctrl.IsLoitering())
                return;

            dancer.m_fLoiterGrace -= dt;
            if (dancer.m_fLoiterGrace > 0)
                return;

            dancer.m_iLoiterAttempts++;
            if (dancer.m_iLoiterAttempts >= 3)
            {
                ctrl.StopLoitering(false);
                dancer.m_iStyle = GPS_EDanceStyle.ROBOT;
                SetupProcedural(dancer, ctrl);
                return;
            }

            ctrl.StartLoitering(null, loiter, true, false, false);
            dancer.m_fLoiterGrace = 2.0;
            return;
        }

        // Estilos fisicos: balanco continuo e lento + acoes espacadas.
        TickJumpRoll(dancer, ctrl);
        ApplyGroove(dancer, ctrl, dt);

        dancer.m_fActionTimer -= dt;
        if (dancer.m_fActionTimer <= 0)
        {
            dancer.m_fActionTimer = GetActionInterval(dancer.m_iStyle);
            dancer.m_iPhase++;
            DoProceduralAction(dancer, ch, ctrl);
        }

        ctrl.SetMovement(dancer.m_fMoveSpeed, GetMoveVector(dancer));

        if (dancer.m_fSpinSpeed != 0)
        {
            float yawDeg = ch.GetYawPitchRoll()[0];
            yawDeg += dancer.m_fSpinSpeed * dt;
            ctrl.SetHeadingAngle(yawDeg * Math.DEG2RAD, false);
        }
    }

    //------------------------------------------------------------------------------------------------
    // Padrao de cada estilo. As acoes sao espacadas (2,0 s a 2,4 s) para dar
    // a sensacao de camera lenta. Pulos e gestos sao raros.
    protected static void DoProceduralAction(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch, SCR_CharacterControllerComponent ctrl)
    {
        if (dancer.m_iStyle == GPS_EDanceStyle.ROBOT)
        {
            if (dancer.m_iPhase % 2 == 0)
                ctrl.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOCROUCH);
            else
                ctrl.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOERECTED);

            if (dancer.m_iPhase % 3 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 8 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.TORNADO)
        {
            if (dancer.m_iPhase % 2 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 4 == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.HOP)
        {
            // Um pulinho a cada 4 acoes (~8 s), nunca em sequencia.
            if (dancer.m_iPhase % 4 == 0)
                StartJump(dancer, ctrl);
            if (dancer.m_iPhase % 5 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 6 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.ROLLER)
        {
            // Giro de disco bem lento; nada de rolamento no chao.
            if (dancer.m_iPhase % 3 == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            if (dancer.m_iPhase % 3 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 5 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.MOONWALK)
        {
            if (dancer.m_iPhase % 3 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 4 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        PlayGesture(ctrl);
    }

    //------------------------------------------------------------------------------------------------
    // Ragdoll lento: o soldado cai e recebe empurroes pequenos, como um
    // breakdance sonolento. Sem arremesso para o ar e sem espasmos por tick.
    protected static void StartRagdoll(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl, float duration)
    {
        ctrl.Ragdoll(duration + 1.5);
        dancer.m_bRagdollActive = true;
        dancer.m_fRagdollTimer = duration;
        dancer.m_fRagdollRefresh = 1.5;
        dancer.m_iJumpHold = 0;
        ctrl.SetJump(0);
        ctrl.SetMovement(0, vector.Forward);
    }

    //------------------------------------------------------------------------------------------------
    protected static void TickRagdoll(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch, SCR_CharacterControllerComponent ctrl, float dt)
    {
        dancer.m_fRagdollTimer -= dt;
        dancer.m_fRagdollRefresh -= dt;

        PhysicsRagdoll rag = PhysicsRagdoll.GetRagdoll(ch);
        if (rag && dancer.m_fRagdollRefresh <= 0)
        {
            ctrl.RefreshRagdoll(1.0);

            int bones = rag.GetNumBones();
            if (bones > 0)
            {
                // Um unico osso por vez, a cada 1.5 s, com forca pequena.
                Physics bone = rag.GetBoneRigidBody(Math.RandomInt(0, bones));
                if (bone && bone.IsDynamic())
                {
                    bone.ApplyImpulse({ Math.RandomFloat(-0.6, 0.6), Math.RandomFloat(0.5, 1.4), Math.RandomFloat(-0.6, 0.6) });
                    bone.ApplyTorque({ Math.RandomFloat(-5.0, 5.0), Math.RandomFloat(-5.0, 5.0), Math.RandomFloat(-5.0, 5.0) });
                }
            }

            dancer.m_fRagdollRefresh = 1.5;
        }

        if (dancer.m_fRagdollTimer > 0)
            return;

        // Fim do ragdoll: levanta devagar e volta a dancar em pe.
        ctrl.RefreshRagdoll(0.0);
        dancer.m_bRagdollActive = false;
        ctrl.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOERECTED);
        ctrl.ForceStance(ECharacterStance.STAND);

        dancer.m_iStyle = GPS_EDanceStyle.ROBOT;
        dancer.m_fActionTimer = 2.0;
        ResetController(ctrl);
        SetupProcedural(dancer, ctrl);
    }

    //------------------------------------------------------------------------------------------------
    protected static vector GetMoveVector(GPS_DanceDancer dancer)
    {
        if (dancer.m_iStyle == GPS_EDanceStyle.TORNADO)
            return { 0, 0, 1 };

        if (dancer.m_iStyle == GPS_EDanceStyle.MOONWALK)
            return { 0, 0, -1 };

        float dir = (float)dancer.m_iMoveDir;
        return { dir, 0, 0 };
    }

    //------------------------------------------------------------------------------------------------
    // Balanco corporal continuo: uma senoide lenta por soldado. E o que da a
    // sensacao de "camera lenta" mesmo entre as acoes discretas.
    protected static void ApplyGroove(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl, float dt)
    {
        if (dancer.m_iStyle == GPS_EDanceStyle.ROBOT)
            return;

        dancer.m_fGroovePhase += dt * dancer.m_fGrooveSpeed;
        if (dancer.m_fGroovePhase > Math.PI2)
            dancer.m_fGroovePhase -= Math.PI2;

        float sway = Math.Sin(dancer.m_fGroovePhase);
        float lean = Math.Cos(dancer.m_fGroovePhase);

        ctrl.SetDynamicStance(0.80 + 0.14 * sway);
        ctrl.SetWantedLeaning(0.12 * lean);
    }

    //------------------------------------------------------------------------------------------------
    protected static float GetActionInterval(int style)
    {
        if (style == GPS_EDanceStyle.ROBOT)
            return 2.0;
        if (style == GPS_EDanceStyle.TORNADO)
            return 2.4;
        if (style == GPS_EDanceStyle.HOP)
            return 2.0;
        if (style == GPS_EDanceStyle.ROLLER)
            return 2.2;
        if (style == GPS_EDanceStyle.MOONWALK)
            return 2.0;

        return 2.0;
    }

    //------------------------------------------------------------------------------------------------
    protected static int GetLoiterType(int style)
    {
        if (style == GPS_EDanceStyle.CHEER)
            return LOITER_CHEERING;
        if (style == GPS_EDanceStyle.BOO)
            return LOITER_BOOING;
        if (style == GPS_EDanceStyle.SIGN)
            return LOITER_SIGN_HOLDING;

        return LOITER_NONE;
    }

    //------------------------------------------------------------------------------------------------
    protected static void PlayGesture(SCR_CharacterControllerComponent ctrl)
    {
        int gesture = ECharacterGestures.POINT_WITH_FINGER;

        int pick = Math.RandomInt(0, 7);
        if (pick == 1)
            gesture = ECharacterGestures.COMMAND_STOP;
        else if (pick == 2)
            gesture = ECharacterGestures.COMMAND_FOLLOW;
        else if (pick == 3)
            gesture = ECharacterGestures.COMMAND_MOVE;
        else if (pick == 4)
            gesture = ECharacterGestures.COMMAND_GET_IN_THAT_VEHICLE;
        else if (pick == 5)
            gesture = ECharacterGestures.COMMAND_GET_IN;
        else if (pick == 6)
            gesture = ECharacterGestures.SALUTE;

        ctrl.TryStartCharacterGesture(gesture, 1800);
    }

    //------------------------------------------------------------------------------------------------
    protected static void StartJump(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl)
    {
        ctrl.SetJump(1.0);
        dancer.m_iJumpHold = 3;
    }

    //------------------------------------------------------------------------------------------------
    // Solta o pulo depois de alguns ticks para nao repetir a acao sem parar
    // (o input do engine e analogico).
    protected static void TickJumpRoll(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl)
    {
        if (dancer.m_iJumpHold <= 0)
            return;

        dancer.m_iJumpHold--;
        if (dancer.m_iJumpHold == 0)
            ctrl.SetJump(0.0);
    }

    //------------------------------------------------------------------------------------------------
    protected static void ResetController(SCR_CharacterControllerComponent ctrl)
    {
        ctrl.SetMovement(0, vector.Forward);
        ctrl.SetJump(0);
        ctrl.SetRoll(0);
        ctrl.SetWantedLeaning(0);
        ctrl.SetBanking(0);
        ctrl.SetDynamicStance(1.0);
    }

    //------------------------------------------------------------------------------------------------
    protected static void DisableDamage(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch)
    {
        DamageManagerComponent dmg = DamageManagerComponent.Cast(ch.FindComponent(DamageManagerComponent));
        if (!dmg)
            return;

        dancer.m_bDamageWasEnabled = dmg.IsDamageHandlingEnabled();
        if (dancer.m_bDamageWasEnabled)
            dmg.EnableDamageHandling(false);
    }

    //------------------------------------------------------------------------------------------------
    protected static void RestoreDamage(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch)
    {
        if (!dancer.m_bDamageWasEnabled)
            return;

        DamageManagerComponent dmg = DamageManagerComponent.Cast(ch.FindComponent(DamageManagerComponent));
        if (dmg)
            dmg.EnableDamageHandling(true);

        dancer.m_bDamageWasEnabled = false;
    }

    //------------------------------------------------------------------------------------------------
    protected static void DeactivateAI(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch)
    {
        AIControlComponent ai = AIControlComponent.Cast(ch.FindComponent(AIControlComponent));
        if (!ai)
            return;

        dancer.m_bAIWasActive = ai.IsAIActivated();
        if (dancer.m_bAIWasActive)
            ai.DeactivateAI();
    }

    //------------------------------------------------------------------------------------------------
    protected static void ActivateAI(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch)
    {
        if (!dancer.m_bAIWasActive)
            return;

        AIControlComponent ai = AIControlComponent.Cast(ch.FindComponent(AIControlComponent));
        if (ai)
            ai.ActivateAI();

        dancer.m_bAIWasActive = false;
    }

    //------------------------------------------------------------------------------------------------
    protected static void StopDancer(GPS_DanceDancer dancer)
    {
        IEntity ent = GPS_AICrew.ResolveEntity(dancer.m_Id);
        SCR_ChimeraCharacter ch = SCR_ChimeraCharacter.Cast(ent);
        if (!ch)
            return;

        SCR_CharacterControllerComponent ctrl = SCR_CharacterControllerComponent.Cast(ch.GetCharacterController());
        if (ctrl)
        {
            ctrl.StopLoitering(false);

            if (dancer.m_bRagdollActive)
            {
                ctrl.RefreshRagdoll(0.0);
                dancer.m_bRagdollActive = false;
            }

            ResetController(ctrl);

            if (ctrl.GetLifeState() == ECharacterLifeState.ALIVE)
                ctrl.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOERECTED);
        }

        RestoreDamage(dancer, ch);
        ActivateAI(dancer, ch);
    }
}
