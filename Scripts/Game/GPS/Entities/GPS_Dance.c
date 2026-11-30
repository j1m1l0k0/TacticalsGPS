//------------------------------------------------------------------------------------------------
// GPS_Dance.c
// Numpad9: soldados IA perto do jogador dançam com movimento 100% procedural.
//
// A coreografia e gerada por matematica + fisica de mola amortecida
// (Lei de Hooke: F = -k*x - c*v), exatamente como no modelo NPCDanceController
// enviado: BPM -> omega = (BPM/60)*2*PI; alvo senoidal do quadril; mola com
// inercia/exagero; rotacoes de quadril, tronco e cabeca com defasagem;
// cambalhota e salto de bailarina com trajetoria parabolica.
//
// Como o addon nao pode criar .agr/.anm, os sinais do Animation Graph sao
// substituidos por entradas do CharacterController (movimento, heading, stance,
// leaning, jump) e, na cambalhota, por rotacao procedural do osso Hips via
// Animation.SetBone. Nada de emotes, gestos ou estilos predefinidos do jogo.
//
// Tudo roda no SERVIDOR (IA e server-authoritative). O cliente so pede o toggle
// por RPC. Tick repetido a 10 Hz por CallLater, sem trabalho por frame.
//------------------------------------------------------------------------------------------------

class GPS_DanceDancer
{
    RplId m_Id;

    // Parametros musicais / de mola (sorteados por soldado).
    float m_fBPM;
    float m_fLateralAmp;
    float m_fFrontAmp;
    float m_fBounceAmp;
    float m_fPhaseLag;
    float m_fSpringK;
    float m_fSpringC;
    float m_fElapsed;
    float m_fSpeed;
    float m_fBaseHeading;
    float m_fNextSpecial;

    // Estado da mola amortecida do quadril.
    vector m_vSpringPos;
    vector m_vSpringVel;

    // Estado do numero especial (0 = cambalhota, 1 = bailarina).
    int m_iSpecial;
    float m_fSpecialTimer;
    float m_fSpecialDuration;
    float m_fSpecialStartYaw;
    float m_fSpecialDegrees;
    float m_fJumpForce;
    int m_iJumpHold;
    TNodeId m_iHipsBone;
    bool m_bHipsBoneReady;

    bool m_bAIWasActive;
    bool m_bDamageWasEnabled;

    //------------------------------------------------------------------------------------------------
    void GPS_DanceDancer(RplId id)
    {
        m_Id = id;

        m_fBPM = Math.RandomFloat(90.0, 155.0);
        m_fLateralAmp = Math.RandomFloat(0.18, 0.38);
        m_fFrontAmp = m_fLateralAmp * Math.RandomFloat(0.5, 0.9);
        m_fBounceAmp = Math.RandomFloat(0.08, 0.18);
        m_fPhaseLag = Math.RandomFloat(0.4, 1.2);
        m_fSpringK = Math.RandomFloat(30.0, 60.0);
        m_fSpringC = Math.RandomFloat(2.0, 5.0);
        m_fElapsed = Math.RandomFloat(0.0, 8.0);
        m_fSpeed = Math.RandomFloat(0.6, 1.1);
        m_fBaseHeading = 0;
        m_fNextSpecial = Math.RandomFloat(6.0, 14.0);

        m_vSpringPos = "0 0 0";
        m_vSpringVel = "0 0 0";

        m_iSpecial = -1;
        m_fSpecialTimer = 0;
        m_fSpecialDuration = 0;
        m_fSpecialStartYaw = 0;
        m_fSpecialDegrees = 0;
        m_fJumpForce = 0;
        m_iJumpHold = 0;
        m_iHipsBone = 0;
        m_bHipsBoneReady = false;

        m_bAIWasActive = false;
        m_bDamageWasEnabled = false;
    }
}

//------------------------------------------------------------------------------------------------
class GPS_Dance
{
    protected static const float GRAVITY = 9.81;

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
            GPS_DanceDancer dancer = new GPS_DanceDancer(id);
            s_aDancers.Insert(dancer);
            ApplyDancer(dancer);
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
    protected static void ApplyDancer(GPS_DanceDancer dancer)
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

        dancer.m_fBaseHeading = ch.GetYawPitchRoll()[0];

        Animation anim = ch.GetAnimation();
        if (anim)
        {
            dancer.m_iHipsBone = anim.GetBoneIndex("Hips");
            dancer.m_bHipsBoneReady = dancer.m_iHipsBone != 0;
        }
    }

    //------------------------------------------------------------------------------------------------
    protected static void TickDancer(GPS_DanceDancer dancer, SCR_ChimeraCharacter ch, SCR_CharacterControllerComponent ctrl, float dt)
    {
        dancer.m_fElapsed += dt;

        float omega = (dancer.m_fBPM / 60.0) * Math.PI2;
        float t = dancer.m_fElapsed * omega;
        float s = Math.Sin(t);

        // 1. Alvo senoidal do quadril: balanco lateral, quicada dupla e
        //    rebolado redondo (Y para cima, convenção do Enfusion).
        vector targetPos;
        targetPos[0] = s * dancer.m_fLateralAmp;
        targetPos[1] = -Math.AbsFloat(s) * dancer.m_fBounceAmp;
        targetPos[2] = Math.Cos(t) * dancer.m_fFrontAmp;

        // 2. Mola amortecida (Lei de Hooke com massa = 1).
        vector displacement = dancer.m_vSpringPos - targetPos;
        vector acceleration = (displacement * -dancer.m_fSpringK) + (dancer.m_vSpringVel * -dancer.m_fSpringC);
        dancer.m_vSpringVel = dancer.m_vSpringVel + (acceleration * dt);
        dancer.m_vSpringPos = dancer.m_vSpringPos + (dancer.m_vSpringVel * dt);

        // 3. Rotacoes do quadril e contrapeso defasado do tronco/cabeca.
        float hipsRoll = dancer.m_vSpringPos[0] * 110.0;
        float hipsYaw = s * 30.0;
        float hipsPitch = Math.Cos(t) * 18.0;
        float chestRoll = -Math.Sin(t - dancer.m_fPhaseLag) * 22.0;
        float headYaw = -hipsYaw - chestRoll;

        float heading = dancer.m_fBaseHeading + hipsYaw + headYaw * 0.15;

        // 4. Numero especial: cambalhota ou bailarina, com arco parabolico.
        if (dancer.m_iSpecial >= 0)
        {
            dancer.m_fSpecialTimer += dt;
            float progress = Math.Clamp(dancer.m_fSpecialTimer / dancer.m_fSpecialDuration, 0.0, 1.0);
            float eased = progress - (Math.Sin(Math.PI2 * progress) / Math.PI2);

            if (dancer.m_iSpecial == 1)
            {
                heading = dancer.m_fSpecialStartYaw + eased * dancer.m_fSpecialDegrees;
            }
            else
            {
                float flipPitch = -eased * 360.0;
                Animation anim = ch.GetAnimation();
                if (anim && dancer.m_bHipsBoneReady)
                    anim.SetBone(ch, dancer.m_iHipsBone, { flipPitch, 0, 0 }, "0 0 0", 1.0);
            }

            if (dancer.m_fSpecialTimer >= dancer.m_fSpecialDuration)
            {
                if (dancer.m_iSpecial == 0)
                {
                    Animation anim = ch.GetAnimation();
                    if (anim && dancer.m_bHipsBoneReady)
                        anim.SetBone(ch, dancer.m_iHipsBone, "0 0 0", "0 0 0", 1.0);
                    // Impacto no pouso injeta velocidade na mola.
                    dancer.m_vSpringVel[1] = -dancer.m_fJumpForce * 0.6;
                }
                else
                {
                    heading = dancer.m_fSpecialStartYaw;
                }

                dancer.m_iSpecial = -1;
            }
        }
        else
        {
            dancer.m_fNextSpecial -= dt;
            if (dancer.m_fNextSpecial <= 0)
            {
                StartSpecial(dancer, ctrl, heading);
                dancer.m_fNextSpecial = Math.RandomFloat(8.0, 16.0);
            }
        }

        // 5. Aplica tudo como entrada fisica do personagem.
        vector dir;
        dir[0] = dancer.m_vSpringPos[0];
        dir[1] = 0;
        dir[2] = dancer.m_vSpringPos[2];
        float len = Math.Sqrt(dir[0] * dir[0] + dir[2] * dir[2]);
        if (len > 0.001)
        {
            dir[0] = dir[0] / len;
            dir[2] = dir[2] / len;
        }
        else
        {
            dir[0] = 0;
            dir[2] = 1;
        }
        ctrl.SetMovement(dancer.m_fSpeed, dir);

        ctrl.SetHeadingAngle(heading * Math.DEG2RAD, false);

        float stance = 0.90 + dancer.m_vSpringPos[1] * 0.8;
        if (stance < 0.78)
            stance = 0.78;
        if (stance > 1.0)
            stance = 1.0;
        ctrl.SetDynamicStance(stance);

        float lean = hipsRoll / 120.0 + chestRoll / 180.0;
        if (lean > 0.45)
            lean = 0.45;
        if (lean < -0.45)
            lean = -0.45;
        ctrl.SetWantedLeaning(lean);

        if (dancer.m_iSpecial < 0 && dancer.m_fNextSpecial > 0.5 && s > 0.985 && dancer.m_iJumpHold <= 0)
        {
            ctrl.SetJump(1.0);
            dancer.m_iJumpHold = 3;
        }

        TickJump(dancer, ctrl);
    }

    //------------------------------------------------------------------------------------------------
    protected static void StartSpecial(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl, float currentHeading)
    {
        dancer.m_fSpecialTimer = 0;
        dancer.m_fSpecialStartYaw = currentHeading;

        if (Math.RandomInt(0, 2) == 0)
        {
            // Cambalhota: giro de 360 no osso Hips durante o tempo de voo.
            dancer.m_iSpecial = 0;
            dancer.m_fJumpForce = Math.RandomFloat(5.0, 6.5);
            dancer.m_fSpecialDegrees = 360.0;
        }
        else
        {
            // Bailarina: 1 ou 2 voltas no ar com aceleracao no fechamento.
            dancer.m_iSpecial = 1;
            dancer.m_fJumpForce = Math.RandomFloat(4.5, 5.5);
            dancer.m_fSpecialDegrees = 360.0 * Math.RandomInt(1, 3);
        }

        dancer.m_fSpecialDuration = (2.0 * dancer.m_fJumpForce) / GRAVITY;
        dancer.m_iJumpHold = 3;
        ctrl.SetJump(1.0);
    }

    //------------------------------------------------------------------------------------------------
    protected static void TickJump(GPS_DanceDancer dancer, SCR_CharacterControllerComponent ctrl)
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
            ctrl.SetUnconscious(false);
            ResetController(ctrl);
        }

        if (dancer.m_iSpecial == 0 && dancer.m_bHipsBoneReady)
        {
            Animation anim = ch.GetAnimation();
            if (anim)
                anim.SetBone(ch, dancer.m_iHipsBone, "0 0 0", "0 0 0", 1.0);
        }

        RestoreDamage(dancer, ch);
        ActivateAI(dancer, ch);
    }
}
