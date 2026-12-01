# AGENTS.md — TacticalGPS (Arma Reforger)

Instruções para agentes de código que trabalham neste repositório.

## Objetivo

Mod de Enforce Script para Arma Reforger que mostra no HUD (canto inferior
direito) e no mapa: latitude/longitude (decimal e DMS), grid de 100 m, altitude,
rumo e velocidade, lista dos outros jogadores (Numpad4) e linha de inimigos no
HUD. Inclui ainda minimapa estilo GTA, pontos vermelhos de NPCs inimigos, pontos
verdes de bots aliados, pontos amarelos de helicópteros, pontos laranja de
tanques e atalhos de teclado para equipar um M21 SWS nativo (com luneta ARTII e
munição M61 AP) pela tecla "/" do numpad, spawnar bots, spawnar
helicópteros, spawnar tanques, alternar os outros jogadores, ligar munição
infinita (jogador, helicópteros e tanques) pelo Numpad7, combustível e antidano
infinitos das viaturas pelo Numpad5, ligar/desligar o
minimapa pelo Numpad8 (também em campanha) e ligar/desligar a dança dos
soldados IA pelo Numpad9.

Restrições de produto:

- **Sem `.layout`**, sem GUIDs no código-fonte e sem GameMode customizado.
- Tudo é criado por script (`WorkspaceWidget.CreateWidget`, `CanvasWidget`).
- Nada de loop pesado por frame: todo o trabalho passa por
  `GPS_Config.UPDATE_INTERVAL` (0.1 s = 10 Hz). A munição infinita usa um
  `CallLater` repetido no servidor com `GPS_Config.AMMO_REFILL_INTERVAL_MS`
  (100 ms) e a proteção de veículos com `GPS_Config.VEHICLE_PROTECT_INTERVAL_MS`
  (100 ms), no mesmo intervalo.
- Documentação em PT-BR e **sem caminhos absolutos** no `README.md`.

## Estrutura

```
Configs/System/
├── chimeraInputCommon.conf      # actions "/" do numpad, Numpad1..5 e Numpad7..9 (override pelo GUID vanilla)
└── chimeraInputCommon.conf.meta # GUID {795184CF9AD764DB}
Scripts/Game/GPS/
├── Core/
│   ├── GPS_Config.c            # constantes e calibração
│   ├── GPS_InfiniteAmmo.c      # munição infinita no servidor (Numpad7)
│   ├── GPS_VehicleProtection.c # combustível + antidano infinitos (Numpad5)
│   └── GPS_PlayerController.c  # ponto de entrada (modded SCR_PlayerController)
├── Geo/
│   └── GPS_Geo.c               # mundo <-> lat/lon + formatação
├── UI/
│   ├── GPS_HUD.c               # HUD procedural
│   ├── GPS_MapMarker.c         # marcador laranja + pontos ciano/vermelhos/verdes/amarelos/laranja
│   └── GPS_MiniMap.c           # minimapa estilo GTA
├── Entities/
│   ├── GPS_AICrew.c            # tripulação IA (piloto/motorista) dos veículos
│   ├── GPS_EnemyRadar.c        # varredura de NPCs hostis
│   ├── GPS_Bots.c              # equipe de bots aliados (Numpad1)
│   ├── GPS_Helicopters.c       # spawn e marcação de helicópteros (Numpad2)
│   ├── GPS_Tanks.c             # spawn e marcação de tanques (Numpad3)
│   └── GPS_Dance.c             # dança dos soldados IA (Numpad9)
└── Gear/
    └── GPS_Gear.c              # "/" do numpad (M21 SWS + luneta ARTII + M61 AP)
```

`afsd-scripts/` contém uma cópia dos fontes de referência da API do jogo.
É somente consulta: **não editar** e não incluir no build do addon.

## Convenções de código (Enforce Script)

- Arquivos `.c` devem ser **UTF-8 sem BOM**. Com BOM o compilador falha com
  `CParser: quoted string not closed on line 1`.
- Vetor literal é `{ x, y, z }`; **nunca** `new vector(...)`.
- `map` é nome de tipo reservado — use `mapEntity` para variáveis.
- Evite operador ternário, `>>` e `string.Empty`.
- `string.Format` usa `%1` a `%9`.
- `CanvasWidget.SetDrawCommands()` exige que o array de comandos continue vivo:
  declare `ref array<ref CanvasWidgetCommand>`.
- Prefira `Resource.Load()` com caminho relativo; não coloque GUID no código.
- **Nunca use `Debug.KeyState()` para atalhos**: a API não é alimentada no
  executável retail (retorna 0 para toda tecla). Use actions do `InputManager`
  via override de `chimeraInputCommon.conf` + `AddActionListener()`.
- Comentários e mensagens de log em PT-BR.

## Armadilhas conhecidas (não repetir)

1. **Minimapa:** depois de `OpenMap()`, **nunca** chamar
   `SCR_MapEntity.SetZoom()`, `ZoomChange()`, `SetPan()` ou
   `WorldToScreenCustom()`. Isso derruba o jogo com
   `Access violation ... at 0x20` (reproduzido em 1.9.0.42).
   Zoom e pan devem ser aplicados direto no `MapWidget`
   (`SetZoom`, `SetOffsetPx`), e a projeção dos pontos é feita por diferença
   de posição em relação ao jogador.
2. `SCR_MapEntity` é singleton: abrir o mapa fullscreen fecha o minimapa.
   O controlador reabre o minimapa após o fechamento do menu.
3. `OpenMap()` não deve ser chamado enquanto um menu estiver aberto.
   Em campanha o minimapa também pode ficar ligado (`MINIMAP_DEFAULT_ON = true`)
   porque o singleton também pertence ao mapa estratégico. O padrão é
   **desligado** (`MINIMAP_DEFAULT_ON = false`, Numpad8 liga); ao desligar, chame
   `GPS_MiniMap.Close()` (fecha o `CloseMap()` no singleton) — só esconder o widget
   deixava o mapa aberto preso na tela. O bloqueio total foi
   removido depois que o zoom perigoso foi trocado por `MapWidget.SetZoom()`; ainda assim
   mantenha o atraso de 8 s antes da primeira abertura, exija
   `SCR_MapEntity.GetMapSizeX/Y() > 0` e leia `Size()`/`Offset()` só uma vez —
   abrir durante a carga (pior com mods adicionais) derrubava o jogo com AV em
   `0x20`.
4. A entrega de arma por "/" do numpad é **local**; servidores autoritativos podem
   rejeitar a inserção no inventário. Para multiplayer, mover para RPC no server.
5. Workbench empacota tudo que estiver na raiz do gproj. Use o staging
   `build-src/` do `PublicarLocal.ps1` para não incluir `afsd-scripts/`.
6. No addon instalado, o `addon.gproj` precisa ficar direto em
   `addons/TacticalGPS/` (um nível abaixo não funciona).
7. `Debug.KeyState()` retorna 0 para toda tecla no executável retail (testado
   em 1.9.0.42). Atalhos devem ser actions do `InputManager`: override de
   `chimeraInputCommon.conf` com o GUID vanilla, `ActionRefs +` no
   `CharacterMovementContext` e `AddActionListener()` no script.
8. IA spawnada no cliente aparece, mas **não simula** (soldados/veículos ficam
   parados). Bots, tanques e helicópteros devem ser criados no servidor via RPC
   e devolvidos ao cliente como `array<RplId>`. Grupos de IA usados em ordens
   precisam ter `RplComponent`: `Prefabs/AI/Groups/Group_Base.et` não tem, então
   `GPS_AICrew.CreateGroup()` usa o prefab de grupo do `SCR_CommandingManagerComponent`.
9. Para a IA dirigir, entre no veículo **antes** de adicionar o agente ao grupo:
   `SCR_AIGroupUtilityComponent` detecta `IN_VEHICLE` em `OnAgentAdded` e registra
   o veículo (subgrupo/fireteam). Sem isso a tripulação ocupa o assento mas não
   recebe a tarefa de dirigir.
10. `BaseMagazineComponent.SetAmmoCount()` e
   `RocketEjectorMuzzleComponent.ReloadBarrel()` só funcionam no **master**.
   Munição infinita tem que ser recarregada no servidor via RPC; foguetes
   precisam de uma entidade nova por cano (`SpawnEntityPrefab` + `ReloadBarrel`),
   não de `SetAmmoCount`. O prefab do foguete vem de
   `SCR_RocketEjectorMuzzleComponent.GetDefaultRocketPrefab()` (o
   `GetDefaultMagazineOrProjectileName()` sozinho não resolve nos pods
   Hydra-70/S-5). Armas de viatura podem estar presas em slots ou no paiol da
   torre, fora da hierarquia de filhos: percorra `SlotManagerComponent` e
   `TurretControllerComponent.GetWeaponManager()/GetInventoryManager()`.
11. A dança (Numpad9) **nunca usa ragdoll** (`RefreshRagdoll(0.0)` não garante
   que o soldado acorde, e ele termina sentado no chão) e **nunca usa emotes,
   gestos ou estilos predefinidos do jogo**. O movimento é gerado por
   `Math.Sin`/`Math.Cos` com parâmetros sorteados por soldado e aplicado como
   entrada ao `CharacterController`. Chame `SetUnconscious(false)` ao
   iniciar/parar.
12. **Minimapa/MapWidget:** o `MapWidget` criado por script precisa do flag
    `EMapOtherComponents.LEGEND_SCALE` no `MapConfiguration`. É ele que
    inicializa a fonte usada pela régua de escala (`%0.0f m`). Zerar
    `OtherComponents` deixa a fonte nula e o engine cai com access violation
    em `0x20` ao desenhar a escala (leitura de `[MapWidget+0x190]` no
    `MapWidget::vfunc[35]`). Mantenha `LEGEND_SCALE` no minimapa.
13. **Combustível/antidano (Numpad5):** `BaseFuelNode.SetFuel()` e
    `DamageManagerComponent.EnableDamageHandling()` só funcionam no **master**,
    então a proteção é aplicada no servidor via RPC (`GPS_VehicleProtection`).
    `EnableDamageHandling(false)` é o **mesmo recurso da proteção de spawn do
    vanilla** (`SCR_SpawnProtectionComponent`) e é o jeito suportado de deixar
    uma viatura imune (tiros, explosões, colisão e fogo). Ao desembarcar ou
    desligar, chame `EnableDamageHandling(true)` — senão a viatura fica
    invulnerável para sempre. Nunca mexa no damage manager de personagens
    (`SCR_CharacterDamageManagerComponent`).
14. **Embarque dos bots:** o waypoint `GetIn` sozinho não basta. O cliente
    reenvia a ordem a cada `BOT_BOARD_RETRY` segundos enquanto faltar alguém
    embarcar; no servidor `GPS_AICrew.OrderBoard()` **não recria** o waypoint
    já existente para o mesmo veículo (recriar cancela quem está no meio do
    caminho) e manda uma mensagem `GetIn` por soldado, preenchendo torres antes
    da carga. O piloto IA espera até `HELI_BOARD_MAX_WAIT` segundos pelos bots.
    O grupo entra em `FIRE_AT_WILL` ao embarcar (`SetCombatReady`).

## Build e validação

Empacotar e instalar o mod local:

```powershell
& "D:\c0de\ArmaReforgeScriptGPS\PublicarLocal.ps1"
```

Gera `publish/data.pak` e copia `addon.gproj`, `data.pak` e
`resourceDatabase.rdb` para `.../My Games/ArmaReforger/addons/TacticalGPS/`.

Publicar no Workshop (upload automático, mesma conta Bohemia logada no
Workbench):

```powershell
& "D:\c0de\ArmaReforgeScriptGPS\PublicarLocal.ps1" -Publish `
  -Version 1.0.1 -ChangeNote "correcao do minimapa"
```

Parâmetros do script: `-Publish` (opcional, liga o upload; sem ele o script só
instala local), `-Version` (usado no upload, formato `MAJOR.MINOR.PATCH`),
`-ChangeNote`, `-PreviewImage` (padrão `thumbnail.png` da raiz) e
`-Screenshots` (padrão `screenshots\`).

O upload é **best-effort**: se falhar (versão repetida, backend, login), o
script apenas emite um aviso e termina com o build local já instalado. Ele usa
`-publishAddon`, `-publishAddonDir`, `-publishAddonVersion`,
`-publishAddonChangeNote`, `-publishAddonPreviewImage` e
`-publishAddonScreenshots`, e confere o `console.log` mais recente exigindo
`Publishing successful`; o exit code do Workbench sozinho não é confiável.
Requisitos:

- Workbench logado e Game Identity vinculada ao Bohemia Account;
- o addon já precisa existir no Workshop: a **primeira** publicação é feita
  pela GUI (`Workbench > Publish Project`). Sem isso o log traz
  `Fetching previous data failed` e o script aborta com essa explicação;
- `-Version` precisa ser maior que a versão já publicada.

Checagem de compilação (Workbench, 0 erros de script):

```powershell
$exe = "<ferramentas>/Workbench/ArmaReforgerWorkbenchSteamDiag.exe"
$argLine = '-gproj "addon.gproj" -addonsDir "<jogo>/addons" -wbModule=ResourceManager -metaFiles -loadBuiltData'
```

`-buildData` sozinho **não** gera `data.pak`; quem gera é `-packAddon`.

Teste de runtime reproduzível (inclui a entidade controlada e o minimapa):

```powershell
& "<jogo>/ArmaReforgerSteam.exe" -addons TacticalGPS `
  -world "{DFAC5FABD11F2390}Missions/26_CombatOpsEveron.conf" -log -nolauncher
```

Ao testar, verificar:

- nenhum `crash.log` na pasta de logs mais recente;
- nenhum `SCRIPT (E)` no `script.log`/`error.log`;
- `GPS` aparece no HUD e no mapa;
- minimapa centralizado, seta girando e pontos vermelhos visíveis;
- linha vermelha no HUD com `INIMIGOS n  PROX ...` quando há NPC hostil perto;
- "/" do numpad entrega o M21; Numpad4 alterna pontos ciano e a lista no HUD (NumLock ligado);
  Numpad5 liga o combustível/antidano infinitos (título do HUD muda para `VEIC INF`,
  tanque cheio e viatura imune a tiros/colisão);
  Numpad7 liga a munição infinita (título do HUD muda para `MUN INFINITA`);
  Numpad8 liga/desliga o minimapa (começa desligado em qualquer modo, `MINIMAP_DEFAULT_ON`);
  Numpad9 liga/desliga a dança (título muda para `DANCA AI`).

Ao finalizar uma mudança: rodar o build, rodar o teste de runtime e conferir
os `.c` com UTF-8 sem BOM e sem `TEST`/`DIAG` remnant.

## Git

- Remote `origin`: repositório GitHub do projeto.
- Única branch: `map` — commits e pushes são feitos nela.
- Mensagens de commit em PT-BR, curtas e descritivas.
- Nunca versionar `publish/`, `build-src/` ou `resourceDatabase.rdb`.
- `PublicarLocal.ps1` fica **apenas local**: está no `.gitignore` e não deve ser
  removido do computador (o script continua disponível para empacotar o mod).

## Antes de responder

Se uma mudança mexe em input, minimapa ou git, confirme explicitamente:

1. build com 0 erros;
2. teste de runtime sem crash;
3. branches locais/remotas sincronizadas;
4. README e `AGENTS.md` coerentes com o código.
