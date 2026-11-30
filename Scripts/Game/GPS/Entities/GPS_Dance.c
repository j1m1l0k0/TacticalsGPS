//------------------------------------------------------------------------------------------------
// GPS_Dance.c
// Numpad9: soldados IA proximos dançam em estilos variados.
//
// Versao robusta: SEM ragdoll. O ragdoll deixava o personagem inconsciente e
// "sentado" no chao quando a animacao de levanta-lo nao terminava. A coreografia
// usa apenas estados controlaveis do CharacterController:
//   - SetMovement / SetHeadingAngle (deslocamento e giro visiveis);
//   - SetDynamicStance / SetWantedLeaning (balanco do corpo);
//   - SetStanceChange / SetJump (passos e pulos esporadicos);
//   - TryStartCharacterGesture (gestos do proprio jogo);
//   - emotes de loitering (CHEERING, BOOING, SIGN_HOLDING).
//
// Tudo roda no SERVIDOR (a IA e server-authoritative). O cliente apenas pede o
// toggle por RPC. A IA e o dano ficam desligados durante a danca e sao
// restaurados ao desligar. O tick e repetido a 10 Hz por CallLater.
//------------------------------------------------------------------------------------------------

enum GPS_EDanceStyle
{
    CHEER,
    BOO,
    SIGN,
    ROBOT,
    TORNADO,
    HOP,
    DISCO,
    MOONWALK,
    COUNT
}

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
    float m_fLoiterGrace;
    float m_fMoveSpeed;
    float m_fSpinSpeed;
    float m_fGroovePhase;
    float m_fGrooveSpeed;
    bool m_bAIWasActive;
    bool m_bDamageWasEnabled;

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
        m_fActionTimer = Math.RandomFloat(0.4, 1.0);
        m_fLoiterGrace = 0;
        m_fMoveSpeed = 0.7;
        m_fSpinSpeed = 0;
        m_fGroovePhase = Math.RandomFloat(0, Math.PI2);
        m_fGrooveSpeed = Math.RandomFloat(0.9, 1.4);
        m_bAIWasActive = false;
        m_bDamageWasEnabled = false;
    }
}

//------------------------------------------------------------------------------------------------
class GPS_Dance
{
    // Valores de SCR_M_ELoiteringType (addon compilado nao ve o modded enum).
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
    // SERVIDOR: liga/desliga. Retorna o novo estado para o HUD do cliente.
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

            // Nao dançamos cadaveres nem personagens em estado de inconsciente.
            // SetUnconscious(false) garante que ninguem fique "sentado" se o
            // jogo tiver colocado o soldado nesse estado por outro motivo.
            if (life != ECharacterLifeState.ALIVE || ctrl.IsUnconscious())
            {
                ctrl.SetUnconscious(false);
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
    protected static int PickStyle()
    {
        int roll = Math.RandomInt(0, 100);

        if (roll < 12)
            return GPS_EDanceStyle.CHEER;
        if (roll < 24)
            return GPS_EDanceStyle.BOO;
        if (roll < 36)
            return GPS_EDanceStyle.SIGN;
        if (roll < 52)
            return GPS_EDanceStyle.ROBOT;
        if (roll < 66)
            return GPS_EDanceStyle.TORNADO;
        if (roll < 80)
            return GPS_EDanceStyle.HOP;
        if (roll < 92)
            return GPS_EDanceStyle.DISCO;

        return GPS_EDanceStyle.MOONWALK;
    }

    //------------------------------------------------------------------------------------------------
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
        ctrl.SetUnconscious(false);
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
    // Parametros iniciais. Velocidades visiveis, mas sem exageros: o olho ve o
    // soldado dançando e ninguem fica parado ou "sentado".
    protected static void SetupProcedural(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl)
    {
        dancer.m_iPhase = 0;
        dancer.m_fActionTimer = Math.RandomFloat(0.4, 1.0);
        dancer.m_fMoveSpeed = 0.75;
        dancer.m_fSpinSpeed = 0;
        ctrl.SetWantedLeaning(0);
        ctrl.SetDynamicStance(1.0);

        if (dancer.m_iStyle == GPS_EDanceStyle.ROBOT)
        {
            dancer.m_fMoveSpeed = 0.75;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.TORNADO)
        {
            dancer.m_fMoveSpeed = 0.6;
            dancer.m_fSpinSpeed = Math.RandomFloat(70.0, 110.0);
            if (Math.RandomInt(0, 2) == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.HOP)
        {
            dancer.m_fMoveSpeed = 0.85;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.DISCO)
        {
            dancer.m_fMoveSpeed = 0.6;
            dancer.m_fSpinSpeed = Math.RandomFloat(45.0, 75.0);
            if (Math.RandomInt(0, 2) == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            return;
        }

        dancer.m_fMoveSpeed = 0.7; // MOONWALK
    }

    //------------------------------------------------------------------------------------------------
    protected static void TickDancer(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch, SCR_CharacterControllerComponent ctrl, float dt)
    {
        int loiter = GetLoiterType(dancer.m_iStyle);

        // Estilos de torcida: o emote e uma animacao real do jogo e ja e visivel.
        if (loiter != LOITER_NONE)
        {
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

        // Estilos procedurais: balanco continuo + acoes ritmicas + deslocamento.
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
            if (dancer.m_iPhase % 6 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.TORNADO)
        {
            if (dancer.m_iPhase % 2 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 3 == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.HOP)
        {
            if (dancer.m_iPhase % 3 == 0)
                StartJump(dancer, ctrl);
            if (dancer.m_iPhase % 4 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 5 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        if (dancer.m_iStyle == GPS_EDanceStyle.DISCO)
        {
            if (dancer.m_iPhase % 2 == 0)
                PlayGesture(ctrl);
            if (dancer.m_iPhase % 3 == 0)
                dancer.m_fSpinSpeed = -dancer.m_fSpinSpeed;
            if (dancer.m_iPhase % 4 == 0)
                dancer.m_iMoveDir = -dancer.m_iMoveDir;
            return;
        }

        // MOONWALK
        if (dancer.m_iPhase % 3 == 0)
            PlayGesture(ctrl);
        if (dancer.m_iPhase % 4 == 0)
            dancer.m_iMoveDir = -dancer.m_iMoveDir;
    }

    //------------------------------------------------------------------------------------------------
    // Balanco continuo: senoide por soldado. Nunca baixa o stance a ponto de
    // parecer que o soldado sentou no chao.
    protected static void ApplyGroove(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl, float dt)
    {
        dancer.m_fGroovePhase += dt * dancer.m_fGrooveSpeed;
        if (dancer.m_fGroovePhase > Math.PI2)
            dancer.m_fGroovePhase -= Math.PI2;

        float sway = Math.Sin(dancer.m_fGroovePhase);
        float lean = Math.Cos(dancer.m_fGroovePhase);

        ctrl.SetDynamicStance(0.90 + 0.08 * sway);
        ctrl.SetWantedLeaning(0.25 * lean);
    }

    //------------------------------------------------------------------------------------------------
    protected static vector GetMoveVector(GPS_DanceDancer dancer)
    {
        if (dancer.m_iStyle == GPS_EDanceStyle.TORNADO || dancer.m_iStyle == GPS_EDanceStyle.DISCO)
            return { 0, 0, 1 };

        if (dancer.m_iStyle == GPS_EDanceStyle.MOONWALK)
            return { 0, 0, -1 };

        float dir = (float)dancer.m_iMoveDir;
        return { dir, 0, 0 };
    }

    //------------------------------------------------------------------------------------------------
    protected static float GetActionInterval(int style)
    {
        if (style == GPS_EDanceStyle.ROBOT)
            return 1.2;
        if (style == GPS_EDanceStyle.TORNADO)
            return 1.4;
        if (style == GPS_EDanceStyle.HOP)
            return 1.1;
        if (style == GPS_EDanceStyle.DISCO)
            return 1.3;
        if (style == GPS_EDanceStyle.MOONWALK)
            return 1.2;

        return 1.2;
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

        int pick = Math.RandomInt(0, 6);
        if (pick == 1)
            gesture = ECharacterGestures.COMMAND_STOP;
        else if (pick == 2)
            gesture = ECharacterGestures.COMMAND_FOLLOW;
        else if (pick == 3)
            gesture = ECharacterGestures.COMMAND_MOVE;
        else if (pick == 4)
            gesture = ECharacterGestures.SALUTE;
        else if (pick == 5)
            gesture = ECharacterGestures.COMMAND_GET_IN;

        ctrl.TryStartCharacterGesture(gesture, 1600);
    }

    //------------------------------------------------------------------------------------------------
    protected static void StartJump(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl)
    {
        ctrl.SetJump(1.0);
        dancer.m_iJumpHold = 3;
    }

    //------------------------------------------------------------------------------------------------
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
            ctrl.SetUnconscious(false);
            ResetController(ctrl);

            if (ctrl.GetLifeState() == ECharacterLifeState.ALIVE)
                ctrl.SetStanceChange(ECharacterStanceChange.STANCECHANGE_TOERECTED);
        }

        RestoreDamage(dancer, ch);
        ActivateAI(dancer, ch);
    }
}
