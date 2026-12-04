# Tactical GPS — Arma Reforger

GPS tático em Enforce Script que mostra no HUD (canto superior direito) a
posição do jogador como latitude/longitude (decimal e DMS), grid de 100 m,
altitude, rumo e velocidade. Exibe também a lista dos outros jogadores e a
linha de inimigos detectados. No mapa, o marcador laranja acompanha a
posição, com pontos coloridos para inimigos, bots, helicópteros e tanques.
Inclui minimapa estilo GTA com seta do jogador e pontos dentro do quadro.

Não depende de `.layout`, GUIDs de UI ou GameMode customizado: entra em
qualquer partida ao ser carregado.

## Atalhos do teclado numérico

| Tecla | Ação |
|---|---|
| `/` (numpad) | Entrega M21 SWS com luneta ARTII e munição M61 AP |
| Numpad1 | Spawna 4 bots aliados no grupo do jogador |
| Numpad2 | Spawna helicópteros (UH-1H e Mi-8MT) e marca no mapa |
| Numpad3 | Spawna blindados e marca no mapa |
| Numpad4 | Alterna a lista/pontos dos outros jogadores |
| Numpad5 | Combustível e antidano infinitos nas viaturas |
| Numpad7 | Munição infinita (jogador, helicópteros e blindados) |
| Numpad8 | Liga/desliga o minimapa |
| Numpad9 | Liga/desliga a dança dos soldados IA |

## Funcionalidades

- Detecção de NPCs hostis via TagSystem (pontos vermelhos).
- Bots aliados que obedecem aos comandos do jogo e embarcam automaticamente
  em veículos.
- Munição, combustível e proteção de viaturas aplicados no servidor
  (server-authoritative).
- Tudo roda em intervalo controlado (10 Hz), sem loops pesados por frame.

## Requisitos

- Arma Reforger. Carregue o mod e jogue; nenhuma configuração adicional é
  necessária.
