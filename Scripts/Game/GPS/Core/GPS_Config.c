//------------------------------------------------------------------------------------------------
// GPS_Config.c
// Parâmetros centrais do GPS tático.
//
// IMPORTANTE: os valores de latitude/longitude abaixo são um EXEMPLO.
// Arma Reforger usa ilhas fictícias (Everon / Arland), portanto NÃO existe
// uma latitude/longitude "real" oficial. Calibre os quatro cantos para o
// seu terreno (ou para a região do mundo real que ele representa).
//------------------------------------------------------------------------------------------------

class GPS_Config
{
    // Frequência de atualização em segundos. 0.1 = 10 Hz.
    // Evita trabalho a cada frame: um GPS não precisa de 60 Hz.
    static const float UPDATE_INTERVAL = 0.1;

    //------------------------------------------------------------------------------------------------
    // COMANDOS POR TECLADO NUMERICO
    //------------------------------------------------------------------------------------------------
    // Actions definidas no override de Configs/System/chimeraInputCommon.conf.
    // Debug.KeyState() nao reporta teclas no executavel retail, entao o mod
    // usa listeners do InputManager. NumLock precisa estar ligado.
    static const string ACTION_GEAR = "GPS_Gear";
    static const string ACTION_BOTS = "GPS_Bots";
    static const string ACTION_HELICOPTERS = "GPS_Helicopters";
    static const string ACTION_TANKS = "GPS_Tanks";
    static const string ACTION_OTHERS = "GPS_Others";
    static const string ACTION_INFINITE_AMMO = "GPS_InfiniteAmmo";
    static const string ACTION_VEHICLE_PROTECT = "GPS_VehicleProtect";
    static const string ACTION_MINIMAP = "GPS_MiniMap";
    static const string ACTION_DANCE = "GPS_Dance";

    // Intervalo da recarga de munição infinita no servidor (ms = 10 Hz).
    static const int AMMO_REFILL_INTERVAL_MS = 100;

    // Bots: intervalo (s) entre ordens de embarque enquanto o jogador esta
    // dentro do veiculo e algum soldado do grupo ainda nao entrou.
    static const float BOT_BOARD_RETRY = 3.0;

    //------------------------------------------------------------------------------------------------
    // COMBUSTÍVEL E ANTIDANO INFINITOS DOS VEÍCULOS (Numpad5)
    //------------------------------------------------------------------------------------------------
    // O servidor reaplica a proteção a 10 Hz, mas só toca no tanque quando ele
    // realmente baixou (evita replicar o mesmo valor toda hora).
    static const int VEHICLE_PROTECT_INTERVAL_MS = 100;

    // Folga em litros: abaixo disso o tanque é considerado cheio.
    static const float VEHICLE_FUEL_EPSILON = 0.5;

    // O minimapa começa DESLIGADO em qualquer modo de jogo (o mapa gigante no
    // meio da tela incomodava). Numpad8 liga/desliga durante a partida.
    // Quando ligado ele fica no canto inferior esquerdo; o HUD fica no canto
    // superior direito, sem sobreposição.
    static const bool MINIMAP_DEFAULT_ON = false;

    //------------------------------------------------------------------------------------------------
    // GEORREFERENCIAMENTO (CALIBRE AQUI)
    //------------------------------------------------------------------------------------------------
    // Cantos opostos do terreno, em graus decimais.
    // LAT_SOUTH / LON_WEST  -> canto (x = 0, z = 0)
    // LAT_NORTH / LON_EAST  -> canto oposto (x = sizeX, z = sizeZ)
    static const float LAT_SOUTH = 49.60000;
    static const float LAT_NORTH = 49.82000;
    static const float LON_WEST  = -6.40000;
    static const float LON_EAST  = -6.00000;

    // Em Reforger o eixo Z normalmente cresce para o SUL.
    // Mude para true se, no seu terreno, Z crescente = NORTE.
    static const bool Z_GROWS_NORTH = false;

    // Usado somente enquanto SCR_MapEntity ainda não estiver disponível.
    static const float FALLBACK_SIZE_X = 20480;
    static const float FALLBACK_SIZE_Z = 20480;

    //------------------------------------------------------------------------------------------------
    // RUMO
    //------------------------------------------------------------------------------------------------
    // Correção aplicada ao yaw do jogador antes de exibir o rumo.
    // 0 = usa o yaw cru. Se o rumo aparecer invertido no seu terreno,
    // experimente 180 (ou +/-90 se o mapa estiver rotacionado).
    static const float HEADING_OFFSET = 0;

    //------------------------------------------------------------------------------------------------
    // MARCADOR NO MAPA
    //------------------------------------------------------------------------------------------------
    // Quad opcional do imageset do mapa. Deixe "" para usar o ícone padrão
    // do tipo MDT_CURPOS (configurado pelo vanilla). Se quiser outro desenho,
    // coloque aqui o nome de um quad do imageset do mapa.
    static string MARKER_IMAGE_DEF = "";

    // Escala do ícone no mapa (size, minScale, maxScale).
    // O vanilla calcula: size = pixels / 128 (imageset de 128 px).
    // 32 px => 0.25, com min 0.75x e max 1.5x => 0.1875 / 0.375.
    // Passar 32 direto deixa o ícone 128x maior (quadrado gigante).
    static const float MARKER_ICON_SIZE = 0.25;
    static const float MARKER_ICON_MIN_SCALE = 0.1875;
    static const float MARKER_ICON_MAX_SCALE = 0.375;

    // Esconde o rótulo "JOGADOR" em cima do ícone (o texto continua no info).
    static const bool MARKER_SHOW_TEXT = false;

    // Ponto laranja com soldado escuro por cima (sem texture / imageset).
    static const float MARKER_ICON_RADIUS = 12.0;     // raio do ponto, px
    static const float MARKER_OUTLINE_WIDTH = 2.0;   // contorno escuro, px
    static const float MARKER_LINE_WIDTH = 1.4;      // espessura do soldado, px
    static const float MARKER_SOLDIER_SCALE = 0.75;  // tamanho do soldado dentro do ponto

    // Cor do ponto (RGB em 0..1). Laranja = 1.0, 0.45, 0.05.
    static const float MARKER_DOT_R = 1.0;
    static const float MARKER_DOT_G = 0.45;
    static const float MARKER_DOT_B = 0.05;

    // Outros jogadores: Numpad4 liga/desliga (teclado numerico).
    static const int MAX_OTHER_PLAYERS = 32;

    //------------------------------------------------------------------------------------------------
    // MINIMAPA HUD (estilo GTA)
    //------------------------------------------------------------------------------------------------
    // Tamanho da moldura em pixels, ancorada no canto inferior esquerdo
    // (o HUD do GPS fica no canto superior direito).
    static const int MINIMAP_W = 240;
    static const int MINIMAP_H = 200;
    static const int MINIMAP_BORDER = 3;
    static const int MINIMAP_BARS_H = 10;

    // Zoom em pixels por metro. 0.6 => ~390 m de largura num mapa de 234 px.
    // Aumente para aproximar, diminua para ver mais terreno.
    static const float MINIMAP_ZOOM_PPU = 0.6;

    // Tamanho da seta do jogador no centro do minimapa.
    static const float MINIMAP_ARROW_SCALE = 1.0;

    // Linhas de outros jogadores exibidas dentro do HUD (Numpad4 ligado),
    // ordenadas da mais proxima para a mais distante. Alem delas, o HUD mostra
    // uma linha vermelha com a quantidade de inimigos e o mais proximo.
    static const int HUD_PLAYER_LINES = 4;

    //------------------------------------------------------------------------------------------------
    // INIMIGOS NPC (pontos vermelhos no mapa/minimapa; linha vermelha no HUD)
    //------------------------------------------------------------------------------------------------
    // Raio de detecção em metros e intervalo entre varreduras da lista.
    static const float ENEMY_SCAN_RANGE = 350.0;
    static const float ENEMY_SCAN_INTERVAL = 0.5;
    static const int MAX_ENEMIES = 32;

    // Raio dos pontos em pixels (minimapa / mapa fullscreen).
    static const float ENEMY_DOT_RADIUS = 4.0;
    static const float ENEMY_DOT_RADIUS_MAP = 5.0;

    //------------------------------------------------------------------------------------------------
    // EQUIPE DE BOTS ALIADOS (Numpad1)
    //------------------------------------------------------------------------------------------------
    // Soldados IA da sua facção que acompanham o jogador. Caminho relativo:
    // prefab de soldado com controller de IA do vanilla.
    static const ResourceName BOT_PREFAB = "Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Rifleman.et";
    static const ResourceName BOT_GROUP_PREFAB = "Prefabs/AI/Groups/Group_Base.et";

    // Waypoint vanilla "GetIn" (SCR_BoardingEntityWaypoint). Quando o jogador
    // embarca em um veiculo, o grupo recebe este waypoint e entra junto.
    static const string BOT_BOARD_WAYPOINT_PREFAB = "Prefabs/AI/Waypoints/AIWaypoint_GetIn.et";

    // Quantidade e distancia do spawn em relacao ao jogador.
    static const int BOT_COUNT = 4;
    static const float BOT_SPAWN_RADIUS = 8.0;

    // Pontos amigos (verde) no minimapa e no mapa fullscreen.
    static const float BOT_DOT_RADIUS = 4.0;
    static const float BOT_DOT_RADIUS_MAP = 5.0;

    //------------------------------------------------------------------------------------------------
    // HELICOPTEROS (Numpad2)
    //------------------------------------------------------------------------------------------------
    // Modelos ARMADOS oficiais (Wiki BIS "Arma Reforger:Assets"):
    //   UH-1H Helicopter Gunship - HE  -> UH1H_armed_gunship_HE.et (US)
    //   Mi-8MT Helicopter Gunship - HE -> Mi8MT_armed_gunship_HE.et (URSS)
    // GPS_Helicopters.c resolve o ResourceName completo (com GUID) no catalogo
    // de entidades da faccao; aqui vai apenas o nome do arquivo do prefab.
    static const string HELI_PREFAB_US = "UH1H_armed_gunship_HE.et";
    static const string HELI_PREFAB_USSR = "Mi8MT_armed_gunship_HE.et";
    static const int HELI_COUNT = 2;
    static const float HELI_SPAWN_RADIUS = 20.0;
    static const float HELI_SPAWN_HEIGHT_OFFSET = 1.0;

    // Distancia do waypoint de voo aplicado quando a tripulacao embarcou.
    static const float HELI_WANDER_DISTANCE = 1500.0;

    // Objetivo marcado no mapa: quando o jogador coloca um marcador
    // (custom, militar ou de reconhecimento), o piloto IA voa ate ele em vez
    // de seguir um rumo aleatorio. A ordem e reforcada periodicamente para o
    // marcador poder ser movido/renomeado durante o voo.
    static const float HELI_OBJECTIVE_INTERVAL = 5.0;    // s entre verificacoes
    static const float HELI_OBJECTIVE_REFRESH = 25.0;    // m de mudanca que reordena
    static const float HELI_OBJECTIVE_RADIUS = 40.0;     // raio de conclusao
    static const float HELI_OBJECTIVE_ALTITUDE = 120.0;  // m acima do solo do alvo

    // Tempo (s) que o piloto espera apos o jogador embarcar, para dar tempo
    // de os soldados do grupo entrarem tambem, antes de decolar.
    static const float HELI_TAKEOFF_DELAY = 8.0;

    // Limite (s) que o piloto IA espera os soldados do grupo embarcarem.
    // Depois disso decola mesmo sem eles (evita helicoptero preso no chao).
    static const float HELI_BOARD_MAX_WAIT = 25.0;

    // Reembarque do piloto IA: intervalo (s) entre reforcos da ordem de voltar
    // ao assento depois que o jogador devolve o helicoptero (o motor ejetou a
    // IA quando ele assumiu a direcao).
    static const float HELI_REBOARD_RETRY = 3.0;

    // Piloto IA ativo: entra no assento de piloto e pilota o helicoptero.
    static const ResourceName HELI_PILOT_PREFAB_US = "Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_HeliPilot.et";
    static const ResourceName HELI_PILOT_PREFAB_USSR = "Prefabs/Characters/Factions/OPFOR/USSR_Army/Character_USSR_HeliPilot.et";
    static const float HELI_DOT_RADIUS = 5.0;
    static const float HELI_DOT_RADIUS_MAP = 6.0;

    //------------------------------------------------------------------------------------------------
    // TANQUES (Numpad3)
    //------------------------------------------------------------------------------------------------
    // Blindados do vanilla (nao existem tanques M1A1/T-72 no jogo base).
    // GPS_PrefabResolver resolve o ResourceName completo no catalogo da faccao.
    static const string TANK_PREFAB_1 = "BTR70.et";
    static const string TANK_PREFAB_2 = "BRDM2.et";
    static const string TANK_PREFAB_3 = "M1025.et";
    static const string TANK_FACTION_1 = "USSR";
    static const string TANK_FACTION_2 = "USSR";
    static const string TANK_FACTION_3 = "US";
    static const int TANK_COUNT = 3;
    static const float TANK_SPAWN_RADIUS = 12.0;
    static const float TANK_SPAWN_HEIGHT_OFFSET = 0.5;
    static const float TANK_DOT_RADIUS = 5.0;
    static const float TANK_DOT_RADIUS_MAP = 6.0;

    // Motorista IA de cada blindado.
    static const ResourceName TANK_DRIVER_PREFAB = "Prefabs/Characters/Factions/BLUFOR/US_Army/Character_US_Crew.et";

    // Motorista tatico: o blindado segue o jogador e para quando chega perto.
    // TANK_FOLLOW_DISTANCE tambem e o raio de conclusao do waypoint.
    static const float TANK_FOLLOW_DISTANCE = 25.0;
    static const float TANK_FOLLOW_INTERVAL = 3.0;            // s entre ordens
    static const float TANK_FOLLOW_REFRESH_DISTANCE = 20.0;   // so reordena se o jogador andou isso

    // Reembarque do motorista IA: intervalo (s) entre reforcos da ordem de
    // voltar ao assento depois que o jogador devolve o blindado (o motor
    // ejetou a IA quando ele assumiu a direcao).
    static const float TANK_REBOARD_RETRY = 3.0;

    //------------------------------------------------------------------------------------------------
    // EQUIPAMENTO POR TECLADO (tecla "/" do numpad = KC_DIVIDE)
    //------------------------------------------------------------------------------------------------
    // Fuzil NATIVO M21 SWS (vanilla, sem mod externo): Rifle_M21.et.
    // Luneta ARTII (a luneta dedicada do M21, com reticula de longo alcance)
    // acoplada por script no slot de otica; se nao couber, tenta a UK59 4x8.
    // Municao exclusiva: carregador 7.62x51mm 20rnd M61 AP (perfurante).
    // Caminhos relativos: o Resource.Load resolve pelo ResourceDB, sem GUID.
    static const ResourceName GEAR_RIFLE_PREFAB = "Prefabs/Weapons/Rifles/M14/Rifle_M21.et";
    static const ResourceName GEAR_MAG_PREFAB = "Prefabs/Weapons/Magazines/Magazine_762x51_M14_20rnd_M61_AP.et";
    // 1 carregador vai para dentro da arma + 5 extras no colete/mochila.
    static const int GEAR_MAG_COUNT = 6;
    // Lunetas tentadas no slot de otica, nesta ordem (a compativel vence).
    static const ResourceName GEAR_OPTIC_PREFAB = "Prefabs/Weapons/Attachments/Optics/Optic_ARTII/Optic_ARTII.et";
    static const ResourceName GEAR_OPTIC_PREFAB_ALT = "Prefabs/Weapons/Attachments/Optics/UK59_4x8/Optic_UK59_4x8.et";

    //------------------------------------------------------------------------------------------------
    // DANCA DOS SOLDADOS IA (Numpad9)
    //------------------------------------------------------------------------------------------------
    // A danca roda no servidor a 10 Hz (mesmo intervalo do GPS). O raio e o
    // limite evitam animar centenas de agentes distantes na campanha.
    static const int DANCE_TICK_MS = 100;
    static const float DANCE_RADIUS = 500.0;
    static const int DANCE_MAX_DANCERS = 64;
}
