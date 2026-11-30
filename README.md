# Tactical GPS — Arma Reforger

GPS tático em **Enforce Script** que mostra a posição do jogador como
latitude/longitude (decimal e DMS), grid de 100 m, altitude, rumo e velocidade,
tanto no HUD quanto como marcador no mapa.

Não depende de prefabs, `.layout`, GUIDs de UI ou GameMode customizado: o mod
entra em qualquer partida ao ser carregado.

---

## Estrutura

```
TacticalGPS/
├── addon.gproj
├── README.md
└── Scripts/
    └── Game/
        └── GPS/
            ├── GPS_Config.c            # constantes e calibração
            ├── GPS_Geo.c               # conversão mundo <-> lat/lon + formatação
            ├── GPS_HUD.c               # HUD procedural (sem .layout)
            ├── GPS_MapMarker.c         # MapItem custom no mapa
            └── GPS_PlayerController.c  # ponto de entrada (modded SCR_PlayerController)
```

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
inferior esquerdo; abra o mapa (`M`) para ver o marcador.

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
`TacticalGPS` e **0 erros de script**. Para distribuir na Workshop, use
`Addon Manager → Publish` na GUI.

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
dois cantos opostos. Edite `Scripts/Game/GPS/GPS_Config.c`:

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
  └─ filtra: InPlayMode + controlador local + entidade controlada
      └─ acumula tempo; só age a cada GPS_Config.UPDATE_INTERVAL
          └─ TickGPS()
              ├─ GetOrigin() / GetYawPitchRoll()
              ├─ GPS_Georeference.WorldToLatLon()
              ├─ GPS_Format.*  (strings)
              ├─ GPS_HUD.Update()      (só textos que mudaram)
              └─ GPS_MapMarker.Update() (se o mapa estiver aberto)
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

Pressione **O** (actions `GadgetWatch` / `MapToolWatch`) para ligar/desligar os
**outros jogadores** no mapa: pontos ciano com o nome de cada um. `CTRL+O` está
vinculado a `EditorSessionLoad` — é action do Workbench e não existe no jogo.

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
- `Update(pos, heading, info)` — `SetPos(x, z)`, `SetAngle()`, `SetInfoText()`
  só quando o texto muda.
- `OnMapClose()` — `Recycle()` e limpa referências.

**`modded class SCR_PlayerController`** — ponto de entrada:
- `OnUpdate()` — throttle + gate de autoridade local.
- `InitGPS()` / `TeardownGPS()` — cria e destrói HUD, marcador e callbacks.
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

Dois detalhes que só apareceram no compilador real e já foram corrigidos:

- `.c` em UTF-8 **sem BOM** (BOM gera `quoted string not closed on line 1`).
- `map` é nome de tipo em EnforceScript; variáveis locais usam `mapEntity`.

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
- `WorkspaceWidget` — `CreateWidget(WidgetType, WidgetFlags, Color, int, Widget)`
- `FrameSlot` — `SetAnchorMin/Max()`, `SetPos()`, `SetSize()`
- `TextWidget` - `SetText()`, `SetExactFontSize()`, `SetBold()`, `SetShadow()`

---

## Minimapa HUD (branch `map`)

Minimapa retangular no canto inferior direito, estilo da imagem de referência:

- fundo com o **mapa real do mundo** (`MapWidget` alimentado pelo `MapEntity`
  do jogo, não uma textura estática);
- seta branca do jogador no centro, girada conforme o rumo;
- indicador `N`, moldura escura e três barras coloridas na base.

Funcionamento:

- `GPS_MiniMap.c` cria todos os widgets por script (sem `.layout` e sem GUID).
- `SCR_MapEntity.SetupMapConfig(EMapEntityMode.MINIMAP, ...)` reaproveita o
  config de mapa do GameMode, removendo módulos e componentes de UI para não
  infiltrar compasso/grade/marcadores no minimapa.
- `OpenMap()` + `SetZoom()` + `WorldToScreenCustom()` + `SetPan()` mantêm o
  jogador centralizado.
- O `MapEntity` é um singleton: quando o mapa fullscreen abre, o minimapa é
  fechado pelo vanilla e reaberto automaticamente após o fechamento do menu.
- Tudo segue o mesmo throttle de 10 Hz do restante do GPS; sem loop por frame.

Ajustes em `GPS_Config.c`: `MINIMAP_W`, `MINIMAP_H`, `MINIMAP_BORDER`,
`MINIMAP_BARS_H`, `MINIMAP_ZOOM_PPU` (pixels por metro) e
`MINIMAP_ARROW_SCALE`.

Validação: compile com 0 erros e abertura confirmada em runtime com o config
`{32913D3C51D7736C}Configs/Map/MapFullscreenCoop.conf` (`OnMapOpenComplete`
disparado). A conferência visual final ainda depende de uma sessão de jogo real.

---

## NPCs inimigos (pontos vermelhos)

Além dos outros jogadores (ciano, ligados pela tecla **O**), o mod detecta
soldados NPC hostis e desenha **pontos vermelhos** no minimapa e no mapa
fullscreen. Não é preciso apertar nada: os inimigos aparecem automaticamente.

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

## Arma e munição por atalho (CTRL+B)

Pressione **CTRL+B** para receber, no jogador local:

- fuzil **SVD com mira PSO**, equipado na mão;
- magazine instalada **cheia**;
- carregadores extras cheios no inventário.

Funcionamento:

- `GPS_Gear.c` usa `Resource.Load()` com **caminhos relativos** (sem GUID) e
  `GetGame().SpawnEntityPrefab()` — os prefabs são resolvidos pelo `ResourceDB`.
- A arma entra num slot livre de `EquipedWeaponStorageComponent`; se não houver
  slot, vai para o depósito e é equipada com `TryEquipRightHandItem()`.
- A munição é completada com `BaseMagazineComponent.SetAmmoCount(GetMaxAmmoCount())`.
- A tecla é lida com `Debug.KeyState()` + `Debug.ClearKey()`, sem criar actions
  nem editar arquivos de input. Há cooldown de 1 s para evitar repetição.

Ajustes em `GPS_Config.c`: `SNIPER_PREFAB`, `SNIPER_MAG_PREFAB` e
`SNIPER_MAG_COUNT` (4). Para trocar de arma, basta mudar o caminho do prefab.

Limitações: a entrega é **local** (cliente). Em partida multiplayer
autoritativa o servidor pode rejeitar a inserção no inventário; o ideal nesse
caso é reproduzir a lógica como RPC no servidor. O atalho usa a tecla bruta,
portanto não aparece no menu de controles do jogo.
