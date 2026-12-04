# Comandos do TacticalGPS

Referência rápida dos atalhos e comandos do mod. As teclas são **actions do
InputManager** definidas em `Configs/System/chimeraInputCommon.conf` e ligadas
por `AddActionListener()` no script.

> **Use o teclado numérico com NumLock ligado.** Os comandos são `/` do numpad,
> `Numpad1`, `Numpad2`, `Numpad3`, `Numpad4`, `Numpad5`, `Numpad7`, `Numpad8` e `Numpad9`. Isso evita conflito com
> atalhos do jogo (por exemplo `CTRL+B`). `Debug.KeyState()` não funciona no
> executável retail, por isso o mod usa actions do InputManager.

## Atalhos de teclado

| Tecla | Ação | Efeito no mapa |
|---|---|---|
| **/** (numpad) | Recebe M21 SWS nativo com luneta ARTII, 1x M61 AP na arma e 5 extras | — |
| **Numpad1** | Spawna equipe de bots aliados que seguem o jogador | Pontos verdes |
| **Numpad2** | Spawna um UH-1H gunship (EUA) e um Mi-8MT gunship (URSS) perto do jogador | Pontos amarelos |
| **Numpad3** | Spawna os tanques configurados perto do jogador | Pontos laranja |
| **Numpad4** | Liga/desliga os outros jogadores (pontos ciano no mapa/minimapa + lista dentro do HUD) | Pontos ciano |
| **Numpad5** | Liga/desliga combustível infinito + antidano infinito na viatura em que você está e nas spawnadas | — |
| **Numpad7** | Liga/desliga munição infinita (você, helicópteros e blindados) | — |
| **Numpad8** | Liga/desliga o minimapa HUD (também em campanha) | — |
| **Numpad9** | Liga/desliga a dança dos soldados IA | — |
| **M** | Abre o mapa fullscreen (controle do próprio jogo) | Marcador laranja |

Os comandos têm cooldown de 0,5 s e exigem uma entidade controlada, nenhum menu
aberto e o controlador local. Cada tecla precisa ser solta para disparar de novo.

## Sem atalho (automáticos)

Estes aparecem sozinhos no minimapa e no mapa fullscreen, sem tecla de toggle:

| Elemento | Cor | Detalhe |
|---|---|---|
| Jogador local | Seta no centro | Gira conforme o rumo |
| Inimigos NPC | Pontos vermelhos | Varredura a cada 0,5 s, raio de 350 m |
| Bots aliados | Pontos verdes | Criados por Numpad1 |
| Helicópteros | Pontos amarelos | Criados por Numpad2 |
| Tanques | Pontos laranja | Criados por Numpad3 |

## Detalhes dos atalhos

### / do numpad — Arma e munição
Entrega local do **M21 SWS nativo** (`Prefabs/Weapons/Rifles/M14/Rifle_M21.et`),
com a luneta **ARTII** (luneta dedicada do M21) acoplada no slot de óptica
(se o slot não aceitar, tenta a UK59 4x8; se nenhuma couber, a luneta fica no
inventário). Munição exclusiva: **6 carregadores 7.62x51mm 20rnd M61 AP**
(perfurante) — 1 dentro da arma e 5 extras no colete/mochila, todos cheios.
Não depende de nenhum mod externo: os caminhos são do jogo base, resolvidos
pelo `Resource.Load` sem GUID. A entrega é local: servidores
autoritários podem rejeitar a inserção no inventário (para multiplayer, mover
para RPC no servidor).]}</n

### Numpad1 — Equipe de bots
Spawna 4 soldados IA da sua facção a 8 m do jogador. Eles entram no grupo do
jogador (ou um grupo jogável criado pelo mod, se a missão não tiver um) e
seguem o jogador. Quando você entra em um veículo, recebem a ordem de embarcar
no mesmo veículo; ao sair, voltam a seguir. Aparecem como pontos verdes.

### Numpad2 — Helicópteros
Spawna 2 helicópteros de ataque a 20 m do jogador: **UH-1H gunship HE (EUA)** e
**Mi-8MT gunship HE (URSS)**. Cada um com **piloto IA ativo** correspondente no
assento de piloto. O piloto **espera você embarcar** e decola depois de
`HELI_TAKEOFF_DELAY` segundos (tempo para os soldados do grupo entrarem).
Marcados com pontos amarelos.

### Numpad3 — Blindados
Spawna 3 blindados do vanilla (BTR-70, BRDM-2 e M1025) perto do jogador. Cada
um tem **motorista tático**: o blindado segue você e para a 25 m; se você entrar
no assento de **motorista**, o soldado IA é ejetado e liberado (segui você a pé)
— se entrar como atirador/passageiro, o motorista IA continua dirigindo. Marcados com
pontos laranja. Os prefabs são configuráveis em `GPS_Config.c`.

> O spawn e as ordens de IA de Numpad1..3 são enviados por RPC e executados no
> **servidor**. Entidades spawnadas apenas no cliente ficam paradas porque o
> Arma Reforger é server-authoritative.

### Numpad4 — Outros jogadores
Liga/desliga os pontos ciano dos outros jogadores no mapa e no minimapa **e a
lista dentro do HUD** (até 4 jogadores, do mais próximo ao mais distante, com
nome, distância em metros e rumo relativo: `Nome  123 m  045 N`). O estado é
invertido a cada pressionamento.

### Inimigos no HUD
Sempre ligado (não precisa de tecla): o HUD mostra uma **linha vermelha** com
a quantidade de NPCs hostis detectados e a distância/rumo do mais próximo
(`INIMIGOS 3  PROX 87 m  045 N`). No mapa/minimapa eles são os **pontos
vermelhos**.

### Numpad5 — Combustível e antidano infinitos
Liga/desliga **combustível infinito** e **antidano infinito** para:

- **qualquer viatura em que você esteja** — carro, blindado, helicóptero ou
  barco (vanilla ou de outros mods);
- **helicópteros** (Numpad2);
- **blindados** (Numpad3).

O título do HUD mostra `VEIC INF` (ou combina com os outros modos, ex.:
`MUN + VEIC`). O trabalho roda no **servidor** a cada 100 ms
(`GPS_Config.VEHICLE_PROTECT_INTERVAL_MS`), porque os setters de combustível e
de dano só funcionam no master. O cliente só envia o toggle por RPC.

- **Combustível:** enche os `BaseFuelNode` de cada `FuelManagerComponent` da
  viatura; só reescreve quando o tanque realmente baixou.
- **Antidano:** `DamageManagerComponent.EnableDamageHandling(false)` na viatura
  e nas peças com damage manager próprio (rotores, torres) — o mesmo recurso da
  proteção de spawn do vanilla. A viatura fica imune a tiros, explosões,
  colisão e fogo; personagens não são afetados.
- Ao **desembarcar** (ou desligar), a proteção é desfeita e o dano volta ao
  normal. Quem está dentro continua com o damage manager do próprio personagem:
  um dano de colisão ou explosão forte ainda pode ferir os ocupantes.

### Numpad7 — Munição infinita
Liga/desliga munição infinita para:

- **você**: magazine equipada, carregadores extras e munição do veículo em que
  estiver;
- **helicópteros** (Numpad2): canhões e foguetes;
- **blindados** (Numpad3): canhões e metralhadoras.

O título do HUD mostra `MUN INFINITA` quando está ligado. A recarga roda no
**servidor** a cada 100 ms (`GPS_Config.AMMO_REFILL_INTERVAL_MS`), porque os
setters de munição só funcionam no master. O cliente só envia o toggle por RPC.
Foguetes são repostos com `RocketEjectorMuzzleComponent.ReloadBarrel()`.

> Em multiplayer o toggle é por jogador para a munição pessoal; as viaturas
> spawnadas pelo mod são recarregadas para todos.

### Numpad8 — Minimap HUD
Liga/desliga o minimapa no canto inferior esquerdo (o HUD do GPS fica no
canto superior direito, sem sobreposição).

- Começa **desligado** em qualquer modo (campanha inclusive). Numpad8 liga e
  desliga; ao desligar, o mapa é fechado de verdade no `SCR_MapEntity`
  (`CloseMap()`), não só escondido — senão o mapa ficava preso na tela.

O bloqueio antigo em campanha foi removido porque o zoom que derrubava o jogo
era `SCR_MapEntity.SetZoom()`/`ZoomChange()`. O mod usa somente
`MapWidget.SetZoom()`, que é seguro. A primeira abertura ainda espera 3 s e
nenhum menu pode estar aberto.

### Numpad9 — Dança dos soldados IA
Todos os soldados IA dentro de `DANCE_RADIUS` (500 m) param e dançam em
**câmera lenta**. A IA e o dano deles ficam desligados enquanto a dança está
ligada; ao apertar Numpad9 de novo, voltam ao comportamento normal.

A coreografia é gerada por **matemática pura** (`Math.Sin`/`Math.Cos`), sem
emotes, gestos, estilos predefinidos do jogo, clipes `.anm`/`.fbx` ou ragdoll.
Cada soldado recebe frequência, fase e amplitude únicas. A trajetória pode ser
elipse, oito, vai-e-volta triangular ou espiral; o giro, a altura do corpo, a
inclinação e o pulo são funções contínuas do tempo aplicadas como entrada
física ao `CharacterController`. Ninguém repete o movimento do outro.
Soldados que chegam depois entram na dança automaticamente.

> A dança roda no **servidor** porque a IA é server-authoritative. O cliente
> só pede o toggle por RPC e recebe o estado para o HUD (`DANCA AI`).

### M — Mapa fullscreen
Tecla vanilla do jogo. Ao abrir o mapa, o minimapa é fechado e reaberto
automaticamente após o fechamento do menu.

## Observações

- O HUD não tem tecla de toggle; é exibido enquanto houver entidade controlada
  e nenhum menu estiver aberto.
- Todo o processamento passa por `GPS_Config.UPDATE_INTERVAL` (0,1 s = 10 Hz),
  sem loop pesado por frame.
- O minimapa começa **desligado** em qualquer modo, inclusive campanha
  (`MINIMAP_DEFAULT_ON = false`); use Numpad8 para ligar e desligar. O HUD
  (canto superior direito) e o marcador continuam funcionando.

## Comandos de build e teste (desenvolvimento)

```powershell
# Empacotar e instalar o mod localmente
& ".\PublicarLocal.ps1"

# Teste de runtime (CombatOps Everon)
& "<jogo>\ArmaReforgerSteam.exe" -addons TacticalGPS `
  -world "{DFAC5FABD11F2390}Missions/26_CombatOpsEveron.conf" -log -nolauncher
```

A documentação completa está em `README.md`; as convenções e armadilhas em
`AGENTS.md`.
