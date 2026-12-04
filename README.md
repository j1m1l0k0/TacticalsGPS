# Tactical GPS — Arma Reforger

GPS tático em **Enforce Script** que mostra no HUD (canto superior direito) a
posição do jogador como latitude/longitude (decimal e DMS), grid de 100 m,
altitude, rumo e velocidade — além da lista dos outros jogadores (Numpad4) e da
linha de inimigos detectados. No mapa, o marcador laranja acompanha a posição.
Os atalhos do teclado numérico também spawnam bots/veículos e ligam munição,
combustível e antidano infinitos.

Não depende de prefabs, `.layout`, GUIDs de UI ou GameMode customizado: o mod
entra em qualquer partida ao ser carregado.

Agentes de código: veja `AGENTS.md` para convenções, armadilhas e validação.

---

## Estrutura

```
TacticalGPS/
├── addon.gproj
├── README.md
├── COMMANDS.md
├── Configs/
│   └── System/
│       ├── chimeraInputCommon.conf      # actions "/" do numpad, Numpad1..5 e Numpad7..9
│       └── chimeraInputCommon.conf.meta # override pelo GUID vanilla
└── Scripts/
    └── Game/
        └── GPS/
            ├── Core/
            │   ├── GPS_Config.c            # constantes e calibração
            │   ├── GPS_Resources.c         # cache de Resource.Load (evita "Wrong GUID/name")
            │   ├── GPS_PrefabResolver.c    # resolve prefabs pelo catálogo de entidades (com GUID)
            │   ├── GPS_InfiniteAmmo.c      # munição infinita no servidor (Numpad7)
            │   ├── GPS_VehicleProtection.c # combustível + antidano infinitos (Numpad5)
            │   └── GPS_PlayerController.c  # ponto de entrada (modded SCR_PlayerController)
            ├── Geo/
            │   └── GPS_Geo.c               # conversão mundo <-> lat/lon + formatação
            ├── UI/
            │   ├── GPS_HUD.c               # HUD procedural (sem .layout)
            │   ├── GPS_MapMarker.c         # marcador + pontos dos outros jogadores/inimigos/bots/helicópteros
            │   └── GPS_MiniMap.c           # minimapa estilo GTA (moldura + seta + pontos)
            ├── Entities/
            │   ├── GPS_AICrew.c            # tripulação IA (piloto/motorista) dos veículos
            │   ├── GPS_EnemyRadar.c        # detecção de NPCs hostis (TagSystem)
            │   ├── GPS_Bots.c              # equipe de bots aliados (Numpad1)
            │   ├── GPS_Helicopters.c       # spawn e marcação de helicópteros (Numpad2)
            │   ├── GPS_Tanks.c             # spawn e marcação de blindados (Numpad3)
            │   └── GPS_Dance.c             # dança dos soldados IA (Numpad9)
            └── Gear/
                └── GPS_Gear.c              # entrega do M21 SWS + M61 AP por "/" do numpad
```

---

## Atalhos

| Tecla | Ação |
|---|---|
| **/** (numpad) | Recebe M21 SWS nativo com luneta ARTII, 1x M61 AP na arma e 5 carregadores extras |
| **Numpad1** | Spawna 4 bots aliados no seu grupo, que obedecem aos comandos do jogo |
| **Numpad2** | Spawna um UH-1H gunship (EUA) e um Mi-8MT gunship (URSS) e marca no mapa/minimapa; com você a bordo, o piloto IA decola e voa até o objetivo marcado |
| **Numpad3** | Spawna 3 blindados do vanilla (BTR-70, BRDM-2, M1025) com motorista tático |
| **Numpad4** | Liga/desliga os outros jogadores: pontos ciano no mapa/minimapa + lista dentro do HUD (nome, distância, rumo) |
| **Numpad5** | Liga/desliga combustível infinito e antidano infinito na viatura em que você está (carro, blindado, helicóptero ou barco) e nos helicópteros/blindados spawnados |
| **Numpad7** | Liga/desliga munição infinita (jogador, helicópteros e blindados) |
| **Numpad8** | Liga/desliga o minimapa HUD (também em campanha) |
| **Numpad9** | Liga/desliga a dança dos soldados IA no raio do jogador |
| **M** | Abre o mapa fullscreen (controle do próprio jogo) |

Os inimigos (pontos vermelhos), os bots aliados (pontos verdes), os helicópteros
(pontos amarelos) e os tanques (pontos laranja) não têm atalho de toggle: aparecem
automaticamente no minimapa e no mapa fullscreen. Os inimigos também aparecem
como uma linha vermelha no HUD com a quantidade e o mais próximo.

A dança de Numpad9 é **100% procedural**: não usa emotes, gestos, estilos
predefinidos nem clipes de animação. Cada soldado recebe frequências, fases e
amplitudes próprias; `Math.Sin`/`Math.Cos` geram a trajetória (elipse, oito,
vai-e-volta triangular ou espiral), o giro, a inclinação e o momento do pulo.
Ninguém repete o movimento do outro. Apertar Numpad9 de novo devolve todos ao
comportamento normal.

Use o **teclado numérico com NumLock ligado**; os comandos são `/` do numpad,
`Numpad1` a `Numpad5` e `Numpad7` a `Numpad9`. As teclas são lidas como **actions do InputManager**,
definidas no override `Configs/System/chimeraInputCommon.conf` e conectadas ao
`CharacterMovementContext` com `ActionRefs +`. Isso é necessário porque
`Debug.KeyState()` não reporta teclas no executável retail do jogo.

---

## Instalação / teste

### Workbench (recomendado)

**Forma mais fácil:** dê duplo clique em `AbrirWorkbench.bat`, na raiz do
projeto. Ele abre o Resource Manager com o `-gproj` e o `-addonsDir` corretos,
sem depender da lista de projetos do launcher.

**Pelo launcher do Workbench:** o `ArmaReforger.gproj` precisa estar na lista de
projetos, senão a dependência `58D0FB3206B6F859` não resolve e o projeto não
abre. Use `Add Existing` e adicione, nesta ordem:

1. `<diretorio do jogo>/addons/data/ArmaReforger.gproj`
2. `addon.gproj`

(A lista fica em
`<Documentos>/My Games/ArmaReforgerWorkbench/profile/.projectList_app1890880_user76561199056094905.conf`
— já está com os dois caminhos registrados.)

Depois: abra um mundo (Everon ou Arland) e dê **Play**. O HUD aparece no canto
superior direito (o minimapa, quando ligado pelo Numpad8, usa o canto inferior
esquerdo); abra o mapa (`M`) para ver o marcador.

### Jogo (mod local)

**Forma mais fácil:** execute `PublicarLocal.ps1` (botão direito → Executar com
PowerShell). Ele roda `-packAddon`, gera o `data.pak` e já copia tudo para:

```
<Documentos>/My Games/ArmaReforger/addons/TacticalGPS/
    addon.gproj
    data.pak
    resourceDatabase.rdb
```

⚠️ O `.gproj` tem que ficar **direto** em `addons\TacticalGPS\` — o jogo só
varre um nível dentro de `addons`, então `...\TacticalGPS\pack\` **não funciona**
(foi testado: `Addon 'TacticalGPS' not found`). "Documentos" nesta máquina está
redirecionado para outro diretório.

O comando por trás do script é:

```powershell
& "<diretorio das ferramentas>/Workbench/ArmaReforgerWorkbenchSteamDiag.exe" `
  -gproj "addon.gproj" `
  -addonsDir "<diretorio do jogo>/addons" `
  -wbModule=ResourceManager -packAddon `
  -packAddonDir "publish"
```

> `-buildData` apenas compila recursos; **quem gera o `data.pak` é `-packAddon`**.
> Copiar só os `.c` não funciona.

Para carregar: habilite **TacticalGPS** nos addons do cenário/missão, ou inicie
com `-addons TacticalGPS`. O jogo lê `...\My Games\ArmaReforger\addons` por
padrão; `-addonsDir` só é preciso para outro diretório. Valido com
`ArmaReforgerSteam.exe -addons TacticalGPS`: log mostra `Loaded addons` com o
`TacticalGPS` e **0 erros de script**.

Para publicar no Workshop por linha de comando (upload automático), rode o
Workbench com as flags de publicação — ele empacota, envia e devolve
`Publishing successful` no `console.log`:

```powershell
$exe = "<diretorio das ferramentas>/Workbench/ArmaReforgerWorkbenchSteamDiag.exe"
& $exe `
  -gproj "addon.gproj" `
  -addonsDir "<diretorio do jogo>/addons" `
  -wbModule=ResourceManager `
  -publishAddon `
  -publishAddonDir "publish" `
  -publishAddonVersion "1.0.1" `
  -publishAddonChangeNote "correcao do minimapa" `
  -publishAddonPreviewImage "thumbnail.png"
```

> Requisitos: Workbench logado com Game Identity vinculada ao Bohemia Account e
> o addon já criado no Workshop (a primeira publicação é feita uma vez pela GUI,
> em `Workbench > Publish Project`). Versões também podem vir de
> `-publishAddonChangeNoteFile` e screenshots de `-publishAddonScreenshots`.

### Build headless (CI / validação de scripts)

É o jeito mais rápido de checar erros de compilação sem abrir a GUI. O Workbench
compila os scripts em ~2 s, mas **não encerra sozinho** depois: é preciso matar
o processo ao ver `Game successfully created.` no log.

```powershell
$exe = "<diretorio das ferramentas>/Workbench/ArmaReforgerWorkbenchSteamDiag.exe"
$root = "$([Environment]::GetFolderPath('MyDocuments'))\My Games\ArmaReforgerWorkbench\logs"
$before = @(Get-ChildItem $root -Directory | Select-Object -ExpandProperty Name)
$argLine = '-gproj "addon.gproj" -addonsDir "<diretorio do jogo>/addons" -wbModule=ResourceManager -metaFiles -loadBuiltData'
$p = Start-Process $exe $argLine -PassThru -WindowStyle Hidden
do {
  Start-Sleep -Seconds 1
  $dir = Get-ChildItem $root -Directory | Where-Object { $before -notcontains $_.Name } |
         Sort-Object Name -Descending | Select-Object -First 1
  $ready = $dir -and (Select-String "$($dir.FullName)\console.log" -Pattern 'Game successfully created' -Quiet)
} until ($ready -or $p.HasExited)
if (!$p.HasExited) { $p.Kill() }

$log = Get-Content "$($dir.FullName)\console.log"
if ($log | Select-String 'SCRIPT\s+\(E\)') {
  "FALHOU:"; $log | Select-String 'SCRIPT\s+\(E\)' | ForEach-Object { $_.Line }
} else {
  "OK: 0 erros de script"
}
```

O `-addonsDir` apontando para os addons **do jogo** é obrigatório: sem ele o
Workbench não encontra o addon base (`58D0FB3206B6F859`) e aborta com
`Cannot initialize game project settings!`.

Logs ficam em
`<Documentos>/My Games/ArmaReforgerWorkbench/logs/logs_<data>/console.log` e
`error.log`.

> **Encoding:** os `.c` precisam ser **UTF-8 sem BOM**. Com BOM o compilador
> falha com `CParser: quoted string not closed on line 1` em todos os arquivos.
> No VS Code: canto inferior direito → `UTF-8` (não `UTF-8 with BOM`).

---

## Calibração (o passo que importa)

Everon e Arland são ilhas **fictícias**: não existe latitude/longitude oficial.
O mod usa uma georreferência **afim** (retângulo alinhado aos eixos) definida por
dois cantos opostos. Edite `Scripts/Game/GPS/Core/GPS_Config.c`:

| Constante | Significado |
|---|---|
| `LAT_SOUTH` / `LAT_NORTH` | latitude dos cantos sul e norte do terreno |
| `LON_WEST` / `LON_EAST` | longitude dos cantos oeste e leste |
| `Z_GROWS_NORTH` | `true` se o eixo +Z do terreno aponta para o norte |
| `HEADING_OFFSET` | correção em graus aplicada ao yaw (0 = yaw cru) |
| `MARKER_IMAGE_DEF` | quad opcional do imageset do mapa (vazio = ícone padrão) |
| `UPDATE_INTERVAL` | intervalo de atualização em segundos (0.1 = 10 Hz) |

O tamanho do terreno **não** é constante: é lido em runtime de
`SCR_MapEntity.GetMapSizeX()/GetMapSizeY()`. As constantes `FALLBACK_SIZE_*`
só valem enquanto a entidade de mapa ainda não existe.

### Como escolher os cantos

1. Abra o mapa no Workbench e anote as coordenadas de mundo dos cantos
   (ex.: `(0, 0)` e `(sizeX, sizeZ)`).
2. Decida qual região do mundo real o terreno representa (ou invente uma).
3. Preencha as quatro constantes com os valores correspondentes.
4. Se o latitude/longitude "andar para trás", inverta `Z_GROWS_NORTH`.

Se o terreno tiver rotação em relação aos eixos, troque a interpolação afim por
uma bilinear de 4 cantos em `GPS_Georeference.WorldToLatLon` — o resto do mod
continua igual.

---

## Como funciona

### Fluxo por frame

```
SCR_PlayerController.OnUpdate(timeSlice)      (motor, todo frame)
  ├─ InputManager actions  → "/", Numpad1..5, Numpad7..9 (M21+M61 AP, bots, helis, tanques, outros, veículo, munição, minimapa, dança)
  ├─ TryOpenMiniMap()       → abre o minimapa quando nenhum menu está aberto
  └─ filtra: InPlayMode + controlador local + entidade controlada
      └─ acumula tempo; só age a cada GPS_Config.UPDATE_INTERVAL
          └─ TickGPS()
              ├─ GetOrigin() / GetYawPitchRoll()
              ├─ GPS_Georeference.WorldToLatLon()
              ├─ GPS_Format.*  (strings)
              ├─ GPS_EnemyRadar.Update()   (varredura a 0.5 s, posições a 10 Hz)
              ├─ GPS_HUD.Update() + UpdatePlayers()  (só textos que mudaram)
              ├─ GPS_MapMarker.Update()    (se o mapa estiver aberto)
              └─ GPS_MiniMap.Update()      (se o minimapa estiver aberto)
```

### Classes

**`GPS_Config`** — apenas constantes: intervalo, georreferência, rumo, marcador.
O marcador do mapa é desenhado por script num `CanvasWidget`: um **ponto
laranja** com contorno escuro e um **soldado escuro por cima** (capacete,
patente, rosto e ombros), para se destacar dos ícones do vanilla. Sem texture
nem imageset. Ajuste `MARKER_ICON_RADIUS`, `MARKER_OUTLINE_WIDTH`,
`MARKER_SOLDIER_SCALE`, `MARKER_LINE_WIDTH` e `MARKER_DOT_R/G/B` em
`GPS_Config.c`; o `MapItem` continua existindo só para o texto de informação
ao passar o mouse.

Pressione **Numpad4** para ligar/desligar os **outros jogadores**: pontos ciano
com o nome de cada um no mapa/minimapa **e** uma lista dentro do próprio HUD
(até `HUD_PLAYER_LINES` jogadores, do mais próximo ao mais distante, com nome,
distância em metros e rumo relativo). O HUD também mostra sempre uma **linha
vermelha** com os inimigos detectados (`INIMIGOS 3  PROX 87 m  045 N`).

**`GPS_Resources`** — cache de `Resource.Load`:
- `Get(path)` carrega o `Resource` na primeira chamada e reutiliza nas seguintes
  (mesmo padrão do vanilla, ex.: `SCR_ArsenalItem.m_ItemResource`).
- Evita repetir o aviso `Wrong GUID/name` do motor a cada ordem de IA, waypoint
  ou spawn de veículo; um caminho aparece no log no máximo uma vez por sessão.

**`GPS_PrefabResolver`** — nome completo dos prefabs pelo catálogo:
- `Resolve()` (veículo), `ResolveCharacter()` (bots/tripulação) e
  `ResolveItem()` (armas/munição/óptica) procuram o arquivo no catálogo da
  facção e devolvem o `ResourceName` com GUID.
- Cache por `tipo|facção|arquivo`; se o catálogo não tiver o prefab (ou a facção
  for desconhecida), devolve o caminho relativo original — o carregamento
  continua funcionando.

**`GPS_Georeference`**
- `CreateDefault()` — monta a referência lendo o tamanho real do mapa.
- `WorldToLatLon(pos, out lat, out lon)` — normaliza X/Z para `[0,1]`, trata o
  sentido do eixo Z e interpola entre os cantos.
- `LatLonToWorld(lat, lon)` — inverso, útil para waypoints futuros.

**`GPS_Format`** — funções puras de texto:
- `Fixed(value, decimals)` — formata float com N casas usando só aritmética
  inteira (evita diferenças de `float.ToString` entre versões).
- `DecimalDegrees()` — `49.71234 N   6.12345 W`.
- `DMS()` / `LatLonDMS()` — `49°42'44.4"N`.
- `Grid(pos)` — grid de 100 m (`east north`).
- `NormalizeHeading()` / `Heading()` — `127° SE`.

**`GPS_HUD`** — cria o painel via `WorkspaceWidget.CreateWidget`:
- `Create()` — PanelWidget de fundo + 5 `TextWidget` (título, coords, grid,
  telemetria, status), posicionados com `FrameSlot`.
- `Update(coords, grid, telemetry, status)` — compara com o último valor e só
  chama `SetText()` quando o texto muda (dirty check).
- `SetVisible(bool)` / `Destroy()` — usados na troca de entidade e no teardown.

**`GPS_MapMarker`** — `MapItem` custom (sem entidade):
- `OnMapOpen()` — `SCR_MapEntity.CreateCustomMapItem()`, `SetBaseType(MDT_CURPOS)`,
  `MapDescriptorProps` (cor, contorno, escala) + `Activate(true)`.
- `Update(pos, heading, info, localId, radar, bots, helis)` — `SetPos(x, z)`, `SetAngle()`,
  `SetInfoText()` só quando o texto muda; desenha também os pontos ciano dos
  outros jogadores, vermelhos dos inimigos, verdes dos bots e amarelos dos
  helicópteros num `CanvasWidget`.
- `SetShowOthers(bool)` — alternado por Numpad4.
- `OnMapClose()` — `Recycle()` e limpa referências.

**`GPS_MiniMap`** — minimapa estilo GTA (moldura + seta + pontos):
- `Open()` — cria os widgets por script (painel + `CanvasWidget`). **Não** usa
  `MapWidget` nem `OpenMap()`: o fundo de terreno foi removido porque
  "emprestar" o `SCR_MapEntity` singleton derrubava o jogo (access violation).
- `Update()` — seta do jogador girando conforme o rumo e pontos (inimigos,
  bots, helicópteros, tanques) projetados por diferença de posição em relação
  ao jogador, que fica no centro do quadro; ponto fora da moldura não desenha.
- `SetVisible()` / `Close()` / `Destroy()` — Numpad8 liga/desliga; menus
  escondem o quadro.

**`GPS_EnemyRadar`** — varredura local de NPCs hostis:
- `TagSystem.GetTagsInRange(..., ETagCategory.NameTag)` a cada 0.5 s.
- Filtra por `Faction.IsFactionEnemy()` e ignora mortos
  (`GetLifeState() != ALIVE`).
- Posições relidas a 10 Hz; pool fixo de `PolygonDrawCommand`.

**`GPS_Gear`** — atalho `/` do numpad:
- `GPS_PrefabResolver.ResolveItem()` descobre o nome completo (com GUID) do fuzil,
  do carregador e da luneta no catálogo de itens da facção;
  `GPS_Resources.Get()` carrega o `Resource` uma única vez por caminho (sem
  repetir o aviso `Wrong GUID/name`).
- Luneta **ARTII** acoplada no slot de óptica via `AttachmentSlotComponent.CanSetAttachment()`.
- `CharacterControllerComponent.ReloadWeaponWith()` coloca 1x **M61 AP** dentro da
  arma; `TryEquipRightHandItem()` equipa na mão; `BaseMagazineComponent.SetAmmoCount()`
  enche o carregador da arma e os 5 extras no inventário.

**`GPS_InfiniteAmmo`** — atalho Numpad7:
- O cliente pede o toggle por RPC; o servidor cuida da recarga (os setters de
  munição só têm efeito no master).
- `CallLater` repetido a cada `GPS_Config.AMMO_REFILL_INTERVAL_MS` (100 ms).
- Recarrega armas e magazines do jogador, do veículo em que ele está e dos
  helicópteros/blindados spawnados pelo mod; foguetes são repostos com
  `RocketEjectorMuzzleComponent.ReloadBarrel()`.

**`GPS_VehicleProtection`** — atalho Numpad5:
- O cliente pede o toggle por RPC; o servidor aplica (setters de combustível e
  de dano só têm efeito no master).
- Combustível infinito: enche os `BaseFuelNode` de cada `FuelManagerComponent`
  da viatura (só toca no tanque quando ele realmente baixou, para não replicar
  o mesmo valor a cada tick).
- Antidano infinito: `DamageManagerComponent.EnableDamageHandling(false)` nas
  peças da viatura — o mesmo recurso da proteção de spawn do vanilla. Ao
  desembarcar ou desligar, o dano volta a ser processado.
- Cobre qualquer viatura em que o jogador esteja (carro, blindado, helicóptero
  ou barco) e também os helicópteros/blindados spawnados pelo mod.
- `CallLater` repetido a cada `GPS_Config.VEHICLE_PROTECT_INTERVAL_MS` (100 ms).

**`modded class SCR_PlayerController`** — ponto de entrada:
- `OnUpdate()` — throttle + gate de autoridade local; gerencia HUD/mapa.
- `RegisterCommands()` / `UnregisterCommands()` / `OnGPSAction()` — `/` do numpad,
  Numpad1 a Numpad5, Numpad7, Numpad8 e Numpad9 via `AddActionListener()` do
  InputManager, com cooldown de 0,3 s.
- `InitGPS()` / `TeardownGPS()` — cria e destrói HUD, marcador, minimapa,
  radar, bots, helicópteros e callbacks.
- `EnsureGeoreference()` — recria a georreferência quando o mapa real aparece.
- `OnGPSMapOpen()` / `OnGPSMapClose()` — assinados via
  `SCR_MapEntity.GetOnMapOpenComplete()` / `GetOnMapClose()`.
- `TickGPS()` — leitura de posição, conversão, velocidade por delta e update.
- `OnDestroyed()` — remove callbacks e widgets.

---

## Performance

- **Nada roda a 60 Hz**: o trabalho pesado fica atrás de um acumulador de tempo
  (`UPDATE_INTERVAL`, padrão 10 Hz).
- **Dirty checking** em todos os textos: `SetText()` só é chamado quando o
  conteúdo muda.
- **Sem alocações por tick** além das strings exibidas; vetores são tipos de
  valor.
- Velocidade calculada por delta de posição — não depende de física nem de
  componentes de veículo.
- HUD e marcador são criados **uma vez** e apenas atualizados.

---

## Limitações conhecidas / próximos passos

- Georreferência afim (sem rotação de terreno). Para terrenos rotacionados,
  implemente bilinear de 4 cantos.
- Sem persistência de waypoints (o `LatLonToWorld` já deixa o caminho pronto).
- O marcador usa o ícone padrão de `MDT_CURPOS`; se o seu mapa não tiver esse
  ícone no imageset, defina `MARKER_IMAGE_DEF` com um quad válido. O tamanho
  segue a fórmula do vanilla: `size = pixels / 128` (imageset de 128 px). Usar
  `32` direto gera um quadrado gigante; o correto é `0.25`.
- O HUD não tem tecla de toggle; se quiser, adicione uma ação de input e chame
  `SetVisible()`.
- `Grid()` é um grid simples de 100 m. Para o grid oficial do mapa, use
  `SCR_MapEntity.GetGridLabel(pos, 2, 4, " ")`.

---

## Status de validação

Compilado com o Workbench **1.9.0.42** (engine 193598) contra o addon base do
jogo (`58D0FB3206B6F859`): módulo `Game` carregado com 0 erros de script — só
warnings de deprecação do próprio vanilla.

Detalhes que só apareceram no compilador/runtime real e já foram corrigidos:

- `.c` em UTF-8 **sem BOM** (BOM gera `quoted string not closed on line 1`).
- `map` é nome de tipo em EnforceScript; variáveis locais usam `mapEntity`.
- `SCR_MapEntity.SetZoom()`/`ZoomChange()`/`SetPan()` derrubavam o jogo quando
  usados no minimapa; substituídos por chamadas diretas no `MapWidget`.
- `EnableDamageHandling()`/`SetFuel()` só funcionam no master: a proteção de
  veículos passou a rodar no servidor por RPC e o tick usa `CallLater` a 10 Hz.
- `ActionRefs` do `chimeraInputCommon.conf` não usa vírgulas: cada nome fica em
  uma linha, senão o `ActionManager` tenta registrar `,` como action.

Teste de runtime com instrumentação temporária (build isolado em staging):
liga Numpad5, spawn 3 blindados, tanques drenados para ~30% e reenchidos a 100%
em ~6 s, `EnableDamageHandling(false)` nos 3 e `EnableDamageHandling(true)`
ao desligar. Sem `crash.log` e nenhum `SCRIPT (E)` do mod.

---

## Referências de API usadas

- `SCR_PlayerController` — `OnUpdate(float)`, `OnDestroyed(Instigator)`,
  `GetControlledEntity()`
- `IEntity` — `GetOrigin()`, `GetYawPitchRoll()`
- `SCR_MapEntity` — `GetMapInstance()`, `GetMapSizeX/Y()`,
  `CreateCustomMapItem()`, `GetOnMapOpenComplete()`, `GetOnMapClose()`,
  `GetGridLabel()`
- `MapItem` — `SetBaseType()`, `SetImageDef()`, `SetPos()`, `SetAngle()`,
  `SetVisible()`, `SetPriority()`, `SetDisplayName()`, `SetInfoText()`,
  `GetProps()`, `SetProps()`, `Recycle()`
- `MapDescriptorProps` — `SetFrontColor()`, `SetOutlineColor()`, `SetIconSize()`,
  `SetTextVisible()`, `Activate()`
- `WorkspaceWidget` — `CreateWidget(WidgetType, WidgetFlags, Color, int, Widget)`,
  `DPIScale()`, `DPIUnscale()`
- `CanvasWidget` — `SetDrawCommands()`, `GetScreenSize()`
- `FrameSlot` — `SetAnchorMin/Max()`, `SetPos()`, `SetSize()`
- `TextWidget` — `SetText()`, `SetExactFontSize()`, `SetBold()`, `SetShadow()`
- `PolygonDrawCommand` / `LineDrawCommand` — `m_iColor`, `m_fWidth`,
  `m_Vertices`
- `TagSystem` — `GetTagsInRange(..., ETagCategory.NameTag)`
- `SCR_MapMarkerManagerComponent` — `GetInstance()`, `GetStaticMarkers()`,
  `GetDisabledMarkers()`; `SCR_MapMarkerBase` — `GetType()`, `GetMarkerOwnerID()`,
  `GetWorldPos(int[2])`
- `SCR_CharacterControllerComponent` — `GetLifeState()`
- `Debug` — `KeyState()`, `ClearKey()`
- `Resource.Load()`, `GetGame().SpawnEntityPrefab()`,
  `InventoryStorageManagerComponent`, `EquipedWeaponStorageComponent`,
  `BaseMagazineComponent.SetAmmoCount()`
- `FuelManagerComponent` — `GetFuelNodesList()`, `GetTotalFuel()`,
  `GetTotalMaxFuel()`; `BaseFuelNode` — `GetMaxFuel()`, `GetFuel()`, `SetFuel()`
  (todos os setters só no master)
- `DamageManagerComponent` — `IsDamageHandlingEnabled()`,
  `EnableDamageHandling()` (só no master; mesmo recurso do spawn protection)
- `CompartmentAccessComponent` — `GetVehicleIn()`; `IEntity.IsDeleted()`

---

## Minimapa HUD (branch `map`)

Minimapa retangular no canto inferior esquerdo (o HUD fica no canto superior
direito, sem sobreposição):

- **moldura + canvas**: um `PanelWidget` escuro semi-transparente com uma
  `CanvasWidget` por cima, onde a borda branca, a seta e os pontos são
  desenhados por script;
- **seta branca** do jogador no centro, girada conforme o rumo;
- **pontos**: inimigos (vermelhos), bots aliados (verdes), helicópteros
  (amarelos) e blindados (laranja).

Não existe `MapWidget` nem `OpenMap()` nesta versão. O fundo com o terreno foi
removido de propósito: "emprestar" o `SCR_MapEntity` singleton — e principalmente
chamar zoom/pan nativo dele — derrubava o jogo com access violation
(`0x20` / leitura em `0xffffffffffffffff`, reproduzido em 1.9.0.42). A projeção
dos pontos usa apenas a diferença de posição em relação ao jogador, que fica no
centro do quadro; ponto fora da moldura não é desenhado.

- `GPS/UI/GPS_MiniMap.c` cria todos os widgets por script (sem `.layout` e sem GUID).
- `Numpad8` liga/desliga. Começa **desligado** em qualquer modo de jogo
  (inclusive campanha), controlado por `MINIMAP_DEFAULT_ON`. Ao desligar, o
  quadro é escondido — não há mapa do jogo aberto para fechar.
- O tick de `Update()` segue o mesmo throttle de 10 Hz do restante do GPS; sem
  loop por frame.
- A seta e os pontos são comandos de canvas persistentes (`ref`), atualizados
  por posição — sem recriar widgets a cada tick.

Ajustes em `GPS_Config.c`: `MINIMAP_W`, `MINIMAP_H`, `MINIMAP_BORDER`,
`MINIMAP_ZOOM_PPU` (pixels por metro) e `MINIMAP_ARROW_SCALE`.

---

## NPCs inimigos (pontos vermelhos)

Além dos outros jogadores (ciano, ligados por **Numpad4**), o mod detecta
soldados NPC hostis e desenha **pontos vermelhos** no minimapa e no mapa
fullscreen — e mostra no HUD a quantidade e a distância/rumo do mais próximo.
Não é preciso apertar nada: os inimigos aparecem automaticamente.

Funcionamento:

- `GPS_EnemyRadar.c` usa `TagSystem.GetTagsInRange(..., ETagCategory.NameTag)`
  — o mesmo mecanismo dos nametags do vanilla, uma consulta por esfera barata.
- O filtro compara `SCR_ChimeraCharacter.GetFaction()` com
  `SCR_PlayerController.GetLocalControlledEntityFaction()` via
  `Faction.IsFactionEnemy()`; mortos (`GetLifeState() != ALIVE`) são ignorados.
- A lista de entidades é renovada a cada `ENEMY_SCAN_INTERVAL` (0.5 s) e as
  posições são relidas no tick normal de 10 Hz, sem loop por frame.
- Pool fixo de `PolygonDrawCommand` (sem criar/destruir comandos a cada tick).
- No minimapa os pontos são projetados em relação ao jogador, que fica no
  centro; pontos fora da moldura não são desenhados.

Ajustes em `GPS_Config.c`: `ENEMY_SCAN_RANGE` (350 m), `ENEMY_SCAN_INTERVAL`,
`MAX_ENEMIES` (32), `ENEMY_DOT_RADIUS` e `ENEMY_DOT_RADIUS_MAP`.

Limitação: só aparecem inimigos registrados no `TagSystem` na categoria
`NameTag` (soldados do vanilla). NPCs de mods que não se registrarem nessa
categoria não são detectados.

---

## Equipe de bots aliados (Numpad1)

Pressione **Numpad1** para spawnar uma equipe de **4 soldados IA** da sua
facção, perto do jogador. O pedido vai por RPC até o servidor, que cria as
entidades e a IA — spawnar no cliente faria os soldados aparecerem, mas ficarem
parados, porque o Arma Reforger é server-authoritative.

Os bots entram no **grupo do jogador** (grupo *slave* da facção) e passam a
obedecer ao menu de comandos do jogo — mover, atacar, embarcar e sair — tanto a
pé quanto dentro de tanques ou helicópteros. Se a missão não der um grupo ao
jogador, o mod cria um grupo jogável e o coloca nele; como último recurso, cria
um grupo de IA ligado como subgrupo.

Quando você embarca em um veículo, o cliente detecta a mudança e pede ao
servidor um waypoint **`GetIn`** para aquele veículo; os soldados entram
sozinhos. A ordem é **reforçada a cada `BOT_BOARD_RETRY` segundos** enquanto
faltar alguém embarcar, então quem ficou para trás volta a correr para o veículo.
Ao desembarcar, voltam a seguir o jogador.

No helicóptero o grupo embarca **antes da decolagem** e entra em prontidão de
combate (`FIRE_AT_WILL`): as torres (armas de porta) são preenchidas primeiro e
o restante vai para a carga. O piloto IA espera os soldados entrarem por até
`HELI_BOARD_MAX_WAIT` segundos antes de decolar.

- `GPS_Bots.c` guarda só os `RplId` recebidos do servidor; as posições dos
  pontos verdes vêm das entidades replicadas.
- No servidor os bots são ativados com `ActivateAI()` e adicionados ao grupo
  slave via `AddAIToSlaveGroup()`; o waypoint de seguir é
  `Prefabs/AI/Waypoints/AIWaypoint_Follow.et`.
- O embarque automático usa `Prefabs/AI/Waypoints/AIWaypoint_GetIn.et`
  (`SCR_BoardingEntityWaypoint`), o mesmo waypoint do comando "embarcar" vanilla,
  mais uma mensagem `GetIn` por soldado. O waypoint não é recriado quando já
  existe para o mesmo veículo, para não reiniciar quem já está entrando.
- No minimapa e no mapa fullscreen aparecem como **pontos verdes**.
- Ajustes em `GPS_Config.c`: `BOT_PREFAB`, `BOT_GROUP_PREFAB`,
  `BOT_BOARD_WAYPOINT_PREFAB`, `BOT_COUNT`, `BOT_SPAWN_RADIUS`,
  `BOT_BOARD_RETRY`, `BOT_DOT_RADIUS`, `BOT_DOT_RADIUS_MAP`.

O prefab padrão é
`Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et` — em
missões com outra facção, ajuste `BOT_PREFAB` para um prefab compatível.

---

## Helicópteros (Numpad2)

Pressione **Numpad2** para spawnar dois **helicópteros de ataque** perto do jogador
e marcá-los no minimapa e no mapa fullscreen: um **UH-1H gunship HE (EUA)** e um
**Mi-8MT gunship HE (URSS)**. Os nomes dos prefabs seguem a lista oficial da Wiki
BIS (*Arma Reforger:Assets*): `UH1H_armed_gunship_HE.et` e
`Mi8MT_armed_gunship_HE.et`.

- `GPS_Helicopters.c` pede o spawn por RPC; o **servidor** cria os veículos e o
  piloto e devolve os `RplId` ao cliente. Veículos exigem o `ResourceName` com
  GUID; o mod obtém esse nome em runtime no **catálogo de entidades da facção**
  (`US.conf` / `USSR.conf`), então nenhum GUID fica no código-fonte.
- Cada helicóptero recebe um **piloto IA ativo** do modelo correspondente
  (`Character_US_HeliPilot.et` / `Character_USSR_HeliPilot.et`), colocado
  diretamente no assento por `CompartmentAccessComponent.GetInVehicle()`.
  O piloto **espera**: só decola depois que o jogador embarca e os soldados do
  grupo entram (até `HELI_BOARD_MAX_WAIT` segundos de tolerância), com um atraso
  de `HELI_TAKEOFF_DELAY` segundos. A decolagem é uma ordem enviada ao servidor,
  que cria um waypoint de movimento para o grupo do piloto.
- **Objetivo marcado:** com o voo iniciado, o cliente lê o marcador de mapa mais
  próximo de você (custom, militar ou de reconhecimento, só do próprio jogador)
  em `SCR_MapMarkerManagerComponent`, soma `HELI_OBJECTIVE_ALTITUDE` metros acima
  do solo e manda a posição ao servidor por RPC. O servidor substitui o rumo
  aleatório da decolagem por um waypoint de movimento até o objetivo. A cada
  `HELI_OBJECTIVE_INTERVAL` segundos o marcador é relido; se ele se moveu mais de
  `HELI_OBJECTIVE_REFRESH` metros, o piloto recebe a nova ordem. Sem marcador, o
  voo continua no rumo aleatório (`HELI_WANDER_DISTANCE`).
- Se você assumir o assento de piloto, o piloto IA é liberado; ao desembarcar,
  ele é chamado de volta ao assento (`HELI_REBOARD_RETRY`) e retoma o voo até o
  objetivo.
- A posição é relida a cada tick, então o marcador acompanha o helicóptero se ele se mover.
- No minimapa e no mapa fullscreen aparecem como **pontos amarelos**.
- Ajustes em `GPS_Config.c`: `HELI_PREFAB_US`, `HELI_PREFAB_USSR`, `HELI_COUNT`,
  `HELI_SPAWN_RADIUS`, `HELI_SPAWN_HEIGHT_OFFSET`, `HELI_PILOT_PREFAB_US`,
  `HELI_PILOT_PREFAB_USSR`, `HELI_TAKEOFF_DELAY`, `HELI_BOARD_MAX_WAIT`,
  `HELI_WANDER_DISTANCE`, `HELI_OBJECTIVE_INTERVAL`, `HELI_OBJECTIVE_REFRESH`,
  `HELI_OBJECTIVE_RADIUS`, `HELI_OBJECTIVE_ALTITUDE`, `HELI_DOT_RADIUS`,
  `HELI_DOT_RADIUS_MAP`.

Troque os prefabs em `GPS_Config.c` se quiser outras variantes (por exemplo
`UH1H_armed.et` ou `Mi8MT_armed.et`).

---

## Blindados (Numpad3)

Pressione **Numpad3** para spawnar 3 blindados do vanilla **ao seu redor**
(**BTR-70**, **BRDM-2** e **M1025**) e marcá-los no minimapa e no mapa fullscreen.
Cada veículo recebe um **motorista tático**: o soldado IA entra no assento de
motorista e conduz o blindado atrás de você, parando a `TANK_FOLLOW_DISTANCE`
metros. Se você entrar no próprio blindado, o motorista não recebe ordem.

Os antigos prefabs `M1A1.et`, `T72A.et` e `T72B.et` **não existem no jogo base**
e por isso nunca spawnavam. O `GPS_PrefabResolver.c` resolve o ResourceName
completo (com GUID) no catálogo de entidades da facção — o mesmo mecanismo
usado pelos helicópteros.

- `GPS_Tanks.c` pede o spawn por RPC e o servidor cria os blindados e o
  motorista de cada um; o cliente só acompanha os marcadores e envia a ordem de
  seguir quando você se afasta mais que `TANK_FOLLOW_REFRESH_DISTANCE`.
- A posição é relida a cada tick, então o marcador acompanha o blindado se ele se mover.
- No minimapa e no mapa fullscreen aparecem como **pontos laranja**.
- Ajustes em `GPS_Config.c`: `TANK_PREFAB_1/2/3`, `TANK_FACTION_1/2/3`, `TANK_COUNT`,
  `TANK_SPAWN_RADIUS`, `TANK_SPAWN_HEIGHT_OFFSET`, `TANK_DRIVER_PREFAB`,
  `TANK_FOLLOW_DISTANCE`, `TANK_FOLLOW_INTERVAL`, `TANK_FOLLOW_REFRESH_DISTANCE`,
  `TANK_DOT_RADIUS`, `TANK_DOT_RADIUS_MAP`.

Os prefabs padrão são configuráveis em `GPS_Config.c` e devem existir no jogo/mods
carregados; se um prefab não existir, ele é ignorado no spawn.

---

## Arma e munição por atalho (/ do numpad)

Pressione **/** do teclado numérico (NumLock ligado) para receber, no jogador
local, **sem depender de nenhum mod externo**:

- fuzil **M21 SWS nativo** (`Prefabs/Weapons/Rifles/M14/Rifle_M21.et`) equipado
  na mão, com a luneta **ARTII** acoplada no slot de óptica;
- **1 carregador 7.62x51mm 20rnd M61 AP** (perfurante) dentro da arma, cheio;
- **5 carregadores extras de M61 AP** cheios no colete/mochila.

Funcionamento:

- `GPS_Gear.c` usa `Resource.Load()` com **caminhos relativos do jogo base**
  (sem GUID) e `GetGame().SpawnEntityPrefab()` — os prefabs são resolvidos pelo
  `ResourceDB`. A checagem `if (!res || !res.IsValid())` impede NULL pointer se
  algum caminho antigo (ex.: da Barrett de mod) ainda estiver referenciado.
- A arma entra num slot livre de `EquipedWeaponStorageComponent` e é equipada
  com `TryEquipRightHandItem()`; a arma antiga do slot é descartada.
- A luneta é acoplada no slot de óptica via `AttachmentSlotComponent.CanSetAttachment()`
  (ARTII primeiro; se não couber, tenta a UK59 4x8; se nenhuma couber, fica no depósito).
- O primeiro carregador entra na arma com `CharacterControllerComponent.ReloadWeaponWith()`
  e todos são enchidos com `BaseMagazineComponent.SetAmmoCount(GetMaxAmmoCount())`.
- O atalho é uma action do InputManager (`GPS_Gear`, tecla `KC_DIVIDE`) registrada
  por `AddActionListener()`; há cooldown de 0,3 s para evitar repetição.

Ajustes em `GPS_Config.c`: `GEAR_RIFLE_PREFAB`, `GEAR_MAG_PREFAB`,
`GEAR_OPTIC_PREFAB`, `GEAR_OPTIC_PREFAB_ALT` e `GEAR_MAG_COUNT` (6).

Limitações: a entrega é **local** (cliente). Em partida multiplayer
autoritativa o servidor pode rejeitar a inserção no inventário; o ideal nesse
caso é reproduzir a lógica como RPC no servidor. O atalho usa a tecla bruta,
portanto não aparece no menu de controles do jogo.

---

## Munição infinita (Numpad7)

Pressione **Numpad7** para ligar ou desligar a **munição infinita**. O estado
aparece no título do HUD (`GPS TATICO // MUN INFINITA`).

A recarga cobre:

- **Suas armas**: magazine equipada, carregadores no inventário e munição de
  qualquer veículo em que você esteja;
- **Helicópteros** spawnados por Numpad2 (canhões e foguetes);
- **Blindados** spawnados por Numpad3 (canhões e metralhadoras).

Funcionamento:

- `GPS_InfiniteAmmo.c` roda no **servidor**, porque
  `BaseMagazineComponent.SetAmmoCount()` e
  `RocketEjectorMuzzleComponent.ReloadBarrel()` só têm efeito no master.
- O cliente envia o toggle por RPC (`RPC_GPS_ToggleInfiniteAmmo`) e recebe o
  estado de volta para o HUD (`RPC_GPS_InfiniteAmmoState`).
- Um `CallLater` repetido recarrega a cada `GPS_Config.AMMO_REFILL_INTERVAL_MS`
  (100 ms = 10 Hz). Só escreve quando a contagem está abaixo do máximo, sem
  trabalho por frame.
- Foguetes não usam magazine: cada cano vazio recebe uma nova entidade via
  `ReloadBarrel()`, no mesmo padrão do reabastecimento vanilla. O prefab vem de
  `SCR_RocketEjectorMuzzleComponent.GetDefaultRocketPrefab()` (com fallback para
  `GetDefaultMagazineOrProjectileName()`), então os pods Hydra-70/S-5 também
  enchem.
- A varredura desce a hierarquia do veículo, os itens presos em slots (rack de
  armas, pilones) e o paiol de cada torre (`TurretControllerComponent`), cobrindo
  canhões, metralhadoras e pods de foguete.
- Desligar o Numpad7 interrompe também a recarga dos helicópteros e blindados.

Em partida multiplayer o toggle é por jogador para a munição pessoal, mas as
viaturas spawnadas pelo mod são recarregadas para todos enquanto o modo estiver
ligado. A justificativa é a mesma dos bots e veículos: Reforger é
server-authoritative, então spawnar ou alterar munição apenas no cliente não
teria efeito.

---

## Combustível e antidano infinitos (Numpad5)

Pressione **Numpad5** para ligar ou desligar o **combustível infinito** e o
**antidano infinito** das viaturas. O estado aparece no título do HUD junto com
os outros modos (`GPS TATICO // VEIC INF`; combinado fica `MUN + VEIC`, por exemplo).

Cobre:

- **qualquer viatura em que você esteja** — carro, blindado, helicóptero ou
  barco, inclusive as do vanilla e as de outros mods;
- **helicópteros** spawnados por Numpad2;
- **blindados** spawnados por Numpad3.

Funcionamento:

- `GPS_VehicleProtection.c` roda no **servidor**: `BaseFuelNode.SetFuel()` e
  `DamageManagerComponent.EnableDamageHandling()` só têm efeito no master.
- Combustível: cada `BaseFuelNode` dos `FuelManagerComponent` da viatura volta
  ao máximo; só é reescrito quando o tanque realmente baixou, para não replicar
  o mesmo valor a cada tick.
- Antidano: `EnableDamageHandling(false)` na viatura e nas peças com damage
  manager próprio (rotores, torres) — é o **mesmo recurso da proteção de spawn
  do vanilla** (`SCR_SpawnProtectionComponent`), então a viatura fica imune a
  tiros, explosões, colisão e fogo. Personagens nunca são afetados.
- Ao desembarcar (ou desligar), a proteção é desfeita e o dano volta a ser
  processado normalmente.
- Um `CallLater` repetido reaplica a cada
  `GPS_Config.VEHICLE_PROTECT_INTERVAL_MS` (100 ms = 10 Hz).

Limitações:

- O antidano é da **viatura**. Quem está dentro continua com o damage manager do
  próprio personagem: um dano de colisão ou explosão forte ainda pode ferir os
  ocupantes, mesmo com o veículo imune.
- Viaturas spawnadas pelo mod ficam protegidas para todos os jogadores enquanto
  a proteção de quem ligou estiver ativa (mesma lógica da munição infinita).
- A proteção é desfeita quando você **desembarca** da viatura; as spawnadas pelo
  mod continuam protegidas enquanto o modo estiver ligado.
